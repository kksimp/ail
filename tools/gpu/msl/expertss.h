// The mixture-of-experts feed-forward of experts.h with SIMD groups and shared reads (std.gpu.62, Metal), after gemvk.h's and
// gemvb.h's lanes, gemmb.h and experts.h in one library. For a few tokens `EXPERTS_S` makes each picked expert's products by the
// SIMD-group lanes of a decode step. For a batch the picks are grouped by expert (`experts_count`, `experts_tiles`) and each
// expert's matrices are read once for a tile of its tokens by gemmx.h's `MX_MOE` product; `experts_sum` adds the experts'
// outputs of each token. A "pick" is a token's expert in a slot, number `token * used + slot`.

// `experts_pick` with a threadgroup of 64 a token: the same picks, weights and bits. Each expert counts the experts before it.
kernel void experts_pick_g(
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
    uint gid [[threadgroup_position_in_grid]],
    uint lid [[thread_position_in_threadgroup]])
{
    threadgroup float p[512];
    threadgroup float w[512];
    device const float *l = lg + int(gid) * n;
    device int *id = ids + int(gid) * used;
    // a slot no expert claims (only with a logit that is not a number) still names an expert
    for (int s = int(lid); s < used; s += 64) {
        id[s] = s;
        w[s] = 0.0f;
    }
    threadgroup_barrier(mem_flags::mem_device | mem_flags::mem_threadgroup);
    float mx = l[0];
    for (int e = 1; e < n; e++) mx = l[e] > mx ? l[e] : mx;
    for (int e = int(lid); e < n; e += 64)
        p[e] = gating == 0 ? exp(l[e] - mx) : gating == 1 ? 1.0f / (1.0f + exp(-l[e])) : l[e];
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float sum = 1.0f;
    if (gating == 0) {
        sum = 0.0f;
        for (int e = 0; e < n; e++) sum = sum + p[e];
    }
    for (int e = int(lid); e < n; e += 64) {
        float pe = gating == 0 ? p[e] / sum : p[e];
        float v = has_sel != 0 ? pe + sel[e] : pe;
        int before = 0;
        for (int j = 0; j < n; j++) {
            float pj = gating == 0 ? p[j] / sum : p[j];
            float u = has_sel != 0 ? pj + sel[j] : pj;
            before += (u > v || (u == v && j < e)) ? 1 : 0;
        }
        if (before < used) {
            id[before] = e;
            w[before] = gating == 2 ? exp(pe - mx) : pe;
        }
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float tot = 0.0f;
    for (int s = 0; s < used; s++) tot = tot + w[s];
    float k = as_type<float>(scale_bits);
    if (gating == 2) k = k / tot;
    else if (norm != 0) k = k / (tot < 6.103515625e-05f ? 6.103515625e-05f : tot);
    for (int s = int(lid); s < used; s += 64) wt[int(gid) * used + s] = w[s] * k;
}

// How many of the `npick` picks are each expert's: one thread an expert.
kernel void experts_count(
    device const int *ids [[buffer(0)]],
    device int *cnt [[buffer(1)]],
    constant int &npick [[buffer(2)]],
    uint e [[thread_position_in_grid]])
{
    int c = 0;
    for (int i = 0; i < npick; i++) c += ids[i] == int(e) ? 1 : 0;
    cnt[e] = c;
}

// The picks in the order of their experts (`ord`) and the tiles of `gemm_mx` over them (`tl`, three numbers a tile: the expert,
// its first place in `ord` and the picks, at most `bm`; a tile holds picks of one expert only). Of the `ntile` tiles those past
// the last have no picks. One thread an expert and one for the empty tiles.
kernel void experts_tiles(
    device const int *ids [[buffer(0)]],
    device const int *cnt [[buffer(1)]],
    device int *ord [[buffer(2)]],
    device int *tl [[buffer(3)]],
    constant int &n [[buffer(4)]],
    constant int &npick [[buffer(5)]],
    constant int &bm [[buffer(6)]],
    constant int &ntile [[buffer(7)]],
    uint i [[thread_position_in_grid]])
{
    int e = int(i);
    int at = 0, t = 0;
    for (int j = 0; j < e; j++) {
        at += cnt[j];
        t += (cnt[j] + bm - 1) / bm;
    }
    if (e == n) {
        for (; t < ntile; t++) {
            tl[3 * t] = 0;
            tl[3 * t + 1] = 0;
            tl[3 * t + 2] = 0;
        }
        return;
    }
    int c = cnt[e], k = at;
    if (c == 0) return;
    for (int q = 0; q < npick; q++)
        if (ids[q] == e) ord[k++] = q;
    for (int q = 0; q < c; q += bm) {
        tl[3 * t] = e;
        tl[3 * t + 1] = at + q;
        tl[3 * t + 2] = c - q < bm ? c - q : bm;
        t++;
    }
}

// `out[t * dim + r]`: the outputs `y` of token `t`'s picks (`dim` numbers a pick, halves or f32) times their weights, added in
// order, plus `res` as gk_res does. A thread makes four numbers.
#define EXPERTS_SUM(NAME, T4)                                                                         \
kernel void NAME(                                                                                     \
    device const T4 *y [[buffer(0)]],                                                                 \
    device const float *wt [[buffer(1)]],                                                             \
    device float4 *out [[buffer(2)]],                                                                 \
    device const float4 *res [[buffer(3)]],                                                           \
    constant int &dim [[buffer(4)]],                                                                  \
    constant int &used [[buffer(5)]],                                                                 \
    constant int &has_res [[buffer(6)]],                                                              \
    uint i [[thread_position_in_grid]])                                                               \
{                                                                                                     \
    int d4 = dim / 4, t = int(i) / d4, c = int(i) % d4;                                               \
    float4 a = float4(0.0f);                                                                          \
    for (int s = t * used; s < (t + 1) * used; s++) a = fma(float4(wt[s]), float4(y[s * d4 + c]), a); \
    out[i] = has_res == 0 ? a : fma(float4(has_res == 1 ? 1.0f : as_type<float>(has_res)), a, res[i]); \
}
EXPERTS_SUM(experts_sum, float4)
EXPERTS_SUM(experts_sum_h, half4)

// `experts_gu_FMT` and `experts_down_FMT` by SIMD groups, for a few tokens: `RPS` rows of one pick's gate and up products and
// their activation, or `RPS` rows of a token's down products over all its picks, a SIMD group. `LANEFN` is a stream lane of
// gemvk.h or gemvb.h, its blocks `BN` weights and `BB` bytes, `PB` parts a block. The activations `a` are halves, and with `XH` 1 the
// inputs `x` (`XT` half), else f32. In the down product a pick's parts start at the lane after the last pick's, so short rows
// keep every lane busy.
#define EXPERTS_S(NAME, LANEFN, BN, BB, PB, RPS, XH, XT)                                                              \
kernel void experts_gu_##NAME(                                                                                        \
    device const uchar *wg [[buffer(0)]],                                                                             \
    device const uchar *wu [[buffer(1)]],                                                                             \
    device const XT *x [[buffer(2)]],                                                                                 \
    device const int *ids [[buffer(3)]],                                                                              \
    device half *out [[buffer(4)]],                                                                                   \
    device const float *bg [[buffer(5)]],                                                                             \
    device const float *bu [[buffer(6)]],                                                                             \
    constant int &dim [[buffer(7)]],                                                                                  \
    constant int &npick [[buffer(8)]],                                                                                \
    constant int &ffn [[buffer(9)]],                                                                                  \
    constant int &used [[buffer(10)]],                                                                                \
    constant int &stride [[buffer(11)]],                                                                              \
    constant int &goff [[buffer(12)]],                                                                                \
    constant int &uoff [[buffer(13)]],                                                                                \
    constant int &act [[buffer(14)]],                                                                                 \
    constant int &has_b [[buffer(15)]],                                                                               \
    uint tg [[threadgroup_position_in_grid]],                                                                         \
    uint sg [[simdgroup_index_in_threadgroup]],                                                                       \
    uint nsg [[simdgroups_per_threadgroup]],                                                                          \
    uint lane [[thread_index_in_simdgroup]])                                                                          \
{                                                                                                                     \
    int u = int(tg) * int(nsg) + int(sg), per = (ffn + RPS - 1) / RPS;                                                \
    int ts = u / per, r0 = u % per * RPS;                                                                             \
    if (ts >= npick) return;                                                                                          \
    int row = ids[ts] * stride, nb = dim / BN;                                                                        \
    device const XT *xt = x + ts / used * dim;                                                                        \
    float g[RPS], v[RPS];                                                                                             \
    LANEFN(wg + (ulong)(row + goff) * (ulong)(nb * BB), xt, XH, ffn, nb, r0, int(lane), 32, g);                       \
    LANEFN(wu + (ulong)(row + uoff) * (ulong)(nb * BB), xt, XH, ffn, nb, r0, int(lane), 32, v);                       \
    for (int r = 0; r < RPS; r++) {                                                                                   \
        float a = simd_sum(g[r]), b = simd_sum(v[r]);                                                                 \
        if (lane != 0u || r0 + r >= ffn) continue;                                                                    \
        if (has_b != 0) {                                                                                             \
            a = a + bg[row + goff + r0 + r];                                                                          \
            b = b + bu[row + uoff + r0 + r];                                                                          \
        }                                                                                                             \
        out[ts * ffn + r0 + r] = half(ex_act(act, a, b));                                                             \
    }                                                                                                                 \
}                                                                                                                     \
kernel void experts_down_##NAME(                                                                                      \
    device const uchar *w [[buffer(0)]],                                                                              \
    device const half *a [[buffer(1)]],                                                                               \
    device const int *ids [[buffer(2)]],                                                                              \
    device const float *wt [[buffer(3)]],                                                                             \
    device float *out [[buffer(4)]],                                                                                  \
    device const float *bd [[buffer(5)]],                                                                             \
    device const float *res [[buffer(6)]],                                                                            \
    constant int &dim [[buffer(7)]],                                                                                 \
    constant int &ntok [[buffer(8)]],                                                                                \
    constant int &ffn [[buffer(9)]],                                                                                 \
    constant int &used [[buffer(10)]],                                                                               \
    constant int &has_b [[buffer(11)]],                                                                              \
    constant int &has_res [[buffer(12)]],                                                                            \
    uint tg [[threadgroup_position_in_grid]],                                                                         \
    uint sg [[simdgroup_index_in_threadgroup]],                                                                       \
    uint nsg [[simdgroups_per_threadgroup]],                                                                          \
    uint lane [[thread_index_in_simdgroup]])                                                                          \
{                                                                                                                     \
    int u = int(tg) * int(nsg) + int(sg), per = (dim + RPS - 1) / RPS;                                                \
    int t = u / per, r0 = u % per * RPS;                                                                              \
    if (t >= ntok) return;                                                                                            \
    int nb = ffn / BN, np = nb * PB;                                                                                  \
    float y[RPS];                                                                                                     \
    for (int r = 0; r < RPS; r++) y[r] = 0.0f;                                                                        \
    for (int s = 0; s < used; s++) {                                                                                  \
        int k = t * used + s;                                                                                         \
        float d[RPS];                                                                                                 \
        LANEFN(w + (ulong)(ids[k] * dim) * (ulong)(nb * BB), a + k * ffn, 1, dim, nb, r0,                             \
               (int(lane) + 32 - s * np % 32) % 32, 32, d);                                                           \
        for (int r = 0; r < RPS; r++) y[r] = fma(wt[k], d[r], y[r]);                                                  \
    }                                                                                                                 \
    for (int r = 0; r < RPS; r++) {                                                                                   \
        float v = simd_sum(y[r]);                                                                                     \
        if (lane != 0u || r0 + r >= dim) continue;                                                                    \
        if (has_b != 0) for (int s = t * used; s < (t + 1) * used; s++) v = fma(wt[s], bd[ids[s] * dim + r0 + r], v); \
        int o = t * dim + r0 + r;                                                                                     \
        out[o] = gk_res(has_res, res + o, v);                                                                         \
    }                                                                                                                 \
}
