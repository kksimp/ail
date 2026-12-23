// A mixture-of-experts feed-forward (std.gpu.62), after gemmb.h in one library (its `gb_w_FMT` dequantise 32 weights). The
// expert matrices are stacked: expert `e`'s rows follow expert `e - 1`'s, as GGUF's `ffn_*_exps` have them.

// Each token's picked experts from the router's logits `lg` (`n` a token) into `ids` and their weights `wt` (`used` a token,
// best first; of equal scores the first expert). `gating` 0: the softmax of the logits, 1: their sigmoid, 2: the experts by
// the logits themselves and the softmax over the picked ones. `sel` (where `has_sel`) is added to pick, not to weigh. `norm`:
// the weights over their sum; then times `scale`. One thread a token; `n` at most 512.
kernel void experts_pick(
    device const float *lg [[buffer(0)]],
    device const float *sel [[buffer(1)]],
    device int *ids [[buffer(2)]],
    device float *wt [[buffer(3)]],
    constant int &n [[buffer(4)]],
    constant int &used [[buffer(5)]],
    constant int &gating [[buffer(6)]],
    constant int &has_sel [[buffer(7)]],
    constant int &norm [[buffer(8)]],
    constant int &scale_bits [[buffer(9)]],
    uint t [[thread_position_in_grid]])
{
    device const float *l = lg + int(t) * n;
    device int *id = ids + int(t) * used;
    device float *w = wt + int(t) * used;
    float p[512];
    float mx = l[0];
    for (int e = 1; e < n; e++) mx = l[e] > mx ? l[e] : mx;
    float sum = 0.0f;
    for (int e = 0; e < n; e++) {
        p[e] = gating == 0 ? exp(l[e] - mx) : gating == 1 ? 1.0f / (1.0f + exp(-l[e])) : l[e];
        sum = sum + p[e];
    }
    if (gating == 0) for (int e = 0; e < n; e++) p[e] = p[e] / sum;
    uint taken[16];
    for (int k = 0; k < 16; k++) taken[k] = 0u;
    float tot = 0.0f;
    for (int s = 0; s < used; s++) {
        int best = -1;
        float bv = 0.0f;
        for (int e = 0; e < n; e++) {
            if (((taken[e / 32] >> (e % 32)) & 1u) != 0u) continue;
            float v = has_sel != 0 ? p[e] + sel[e] : p[e];
            if (best < 0 || v > bv) {
                best = e;
                bv = v;
            }
        }
        taken[best / 32] = taken[best / 32] | (1u << (best % 32));
        id[s] = best;
        w[s] = gating == 2 ? exp(p[best] - mx) : p[best];
        tot = tot + w[s];
    }
    float k = as_type<float>(scale_bits);
    if (gating == 2) k = k / tot;
    else if (norm != 0) k = k / (tot < 6.103515625e-05f ? 6.103515625e-05f : tot);
    for (int s = 0; s < used; s++) w[s] = w[s] * k;
}

// The activation of an expert's gate `g` and up `u`: `act` 0 SiLU, 1 GELU in its tanh form, 4 ReLU, 5 the SiLU of 1.702 g with
// g at most 7, times u between -7 and 7 plus 1.
static inline float ex_act(int act, float g, float u) {
    if (act == 1) return 0.5f * g * (1.0f + precise::tanh(0.7978845608028654f * (g + 0.044715f * g * g * g))) * u;
    if (act == 4) return (g > 0.0f ? g : 0.0f) * u;
    if (act == 5) {
        float x = g > 7.0f ? 7.0f : g;
        float y = u > 7.0f ? 7.0f : u < -7.0f ? -7.0f : u;
        return x / (1.0f + exp(-1.702f * x)) * (y + 1.0f);
    }
    return g / (1.0f + exp(-g)) * u;
}

// `y = z + g * y` for each token's row of `n` numbers: the experts' sum `z` plus the shared expert's output `y`, `g` the sigmoid
// of `gate`'s product with the token's input `x` where `has_gate`, else 1. One threadgroup of 64 a token.
kernel void experts_shared(
    device const float *x [[buffer(0)]],
    device const float *gate [[buffer(1)]],
    device const float *z [[buffer(2)]],
    device float *y [[buffer(3)]],
    constant int &n [[buffer(4)]],
    constant int &has_gate [[buffer(5)]],
    uint gid [[threadgroup_position_in_grid]],
    uint lid [[thread_position_in_threadgroup]])
{
    threadgroup float part[64];
    int at = int(gid) * n;
    float s = 0.0f;
    if (has_gate != 0) for (int j = int(lid); j < n; j += 64) s = s + x[at + j] * gate[j];
    part[lid] = s;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (lid == 0) {
        float d = 0.0f;
        for (int l = 0; l < 64; l++) d = d + part[l];
        part[0] = has_gate != 0 ? 1.0f / (1.0f + exp(-d)) : 1.0f;
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float g = part[0];
    for (int j = int(lid); j < n; j += 64) y[at + j] = z[at + j] + g * y[at + j];
}

// `experts_gu_FMT`: number `r` of the activation of token `t`'s expert in slot `s`, `out[(t * used + s) * ffn + r]`, from rows
// `ids * stride + goff + r` of `wg` and `ids * stride + uoff + r` of `wu` by the token's input. One thread a number.
// `experts_down_FMT`: `out[t * dim + r]`, row `r` of each picked expert's down by its activations, times the experts' weights,
// summed over the slots in order. One thread a number. With `has_b` a product has its matrix's bias.
#define EXPERTS(FMT)                                                                                                    \
kernel void experts_gu_##FMT(                                                                                           \
    device const uchar *wg [[buffer(0)]],                                                                               \
    device const uchar *wu [[buffer(1)]],                                                                               \
    device const float *x [[buffer(2)]],                                                                                \
    device const int *ids [[buffer(3)]],                                                                                \
    device float *out [[buffer(4)]],                                                                                    \
    device const float *bg [[buffer(5)]],                                                                               \
    device const float *bu [[buffer(6)]],                                                                               \
    constant int &dim [[buffer(7)]],                                                                                    \
    constant int &rbytes [[buffer(8)]],                                                                                 \
    constant int &ffn [[buffer(9)]],                                                                                    \
    constant int &used [[buffer(10)]],                                                                                  \
    constant int &stride [[buffer(11)]],                                                                                \
    constant int &goff [[buffer(12)]],                                                                                  \
    constant int &uoff [[buffer(13)]],                                                                                  \
    constant int &act [[buffer(14)]],                                                                                   \
    constant int &has_b [[buffer(15)]],                                                                                 \
    uint i [[thread_position_in_grid]])                                                                                 \
{                                                                                                                       \
    int ts = int(i) / ffn, r = int(i) % ffn;                                                                            \
    int row = ids[ts] * stride + r;                                                                                     \
    GbPtr pg = wg + (ulong)(row + goff) * (ulong)rbytes;                                                                \
    GbPtr pu = wu + (ulong)(row + uoff) * (ulong)rbytes;                                                                \
    device const float *xt = x + ts / used * dim;                                                                       \
    float g = 0.0f, u = 0.0f;                                                                                           \
    for (int c = 0; c < dim / 32; c++) {                                                                                \
        float v[32], z[32];                                                                                             \
        gb_w_##FMT(pg, c, v);                                                                                           \
        gb_w_##FMT(pu, c, z);                                                                                           \
        for (int k = 0; k < 32; k++) {                                                                                  \
            float a = xt[32 * c + k];                                                                                   \
            g = fma(v[k], a, g);                                                                                        \
            u = fma(z[k], a, u);                                                                                        \
        }                                                                                                               \
    }                                                                                                                   \
    if (has_b != 0) {                                                                                                   \
        g = g + bg[row + goff];                                                                                         \
        u = u + bu[row + uoff];                                                                                         \
    }                                                                                                                   \
    out[i] = ex_act(act, g, u);                                                                                         \
}                                                                                                                       \
kernel void experts_down_##FMT(                                                                                         \
    device const uchar *w [[buffer(0)]],                                                                                \
    device const float *a [[buffer(1)]],                                                                                \
    device const int *ids [[buffer(2)]],                                                                                \
    device const float *wt [[buffer(3)]],                                                                               \
    device float *out [[buffer(4)]],                                                                                    \
    device const float *bd [[buffer(5)]],                                                                               \
    constant int &dim [[buffer(6)]],                                                                                    \
    constant int &rbytes [[buffer(7)]],                                                                                 \
    constant int &ffn [[buffer(8)]],                                                                                    \
    constant int &used [[buffer(9)]],                                                                                   \
    constant int &has_b [[buffer(10)]],                                                                                 \
    uint i [[thread_position_in_grid]])                                                                                 \
{                                                                                                                       \
    int t = int(i) / dim, r = int(i) % dim;                                                                             \
    float y = 0.0f;                                                                                                     \
    for (int s = t * used; s < (t + 1) * used; s++) {                                                                   \
        GbPtr p = w + (ulong)(ids[s] * dim + r) * (ulong)rbytes;                                                        \
        device const float *as = a + s * ffn;                                                                           \
        float d = 0.0f;                                                                                                 \
        for (int c = 0; c < ffn / 32; c++) {                                                                            \
            float v[32];                                                                                                \
            gb_w_##FMT(p, c, v);                                                                                        \
            for (int k = 0; k < 32; k++) d = fma(v[k], as[32 * c + k], d);                                              \
        }                                                                                                               \
        if (has_b != 0) d = d + bd[ids[s] * dim + r];                                                                   \
        y = fma(wt[s], d, y);                                                                                           \
    }                                                                                                                   \
    out[i] = y;                                                                                                         \
}

EXPERTS(f32)
EXPERTS(f16)
EXPERTS(bf16)
EXPERTS(q8_0)
EXPERTS(q4_0)
EXPERTS(q4_1)
EXPERTS(q5_0)
EXPERTS(q5_1)
EXPERTS(mxfp4)
EXPERTS(q6_k)
EXPERTS(q5_k)
EXPERTS(q4_k)
EXPERTS(q3_k)
EXPERTS(q2_k)
