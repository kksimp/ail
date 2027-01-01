// The mixture-of-experts feed-forward of experts.h with SIMD groups and shared reads (std.gpu.62, Metal), after gemvk.h's and
// gemvb.h's lanes, gemmb.h and experts.h in one library. For a few tokens `EXPERTS_S` makes each picked expert's products by the
// SIMD-group lanes of a decode step. For a batch the picks are grouped by expert (`experts_count`, `experts_tiles`) and each
// expert's matrices are read once for a tile of its tokens by gemmx.h's `MX_MOE` product; `experts_sum` adds the experts'
// outputs of each token. A "pick" is a token's expert in a slot, number `token * used + slot`.

// The picks of one token from its logits `l`, by the `nt` threads of a threadgroup: `experts_pick`'s picks, weights and bits. Each
// expert counts the experts before it. `p` and `w` are scratch; `l` and the slots' first values are written before the call, which
// starts with the barrier.
static inline void ex_pick(
    threadgroup const float *l, threadgroup float *p, threadgroup float *w, device const float *sel, device int *id,
    device float *wt, int n, int used, int gating, int has_sel, int norm, float k, int lid, int nt)
{
    threadgroup_barrier(mem_flags::mem_device | mem_flags::mem_threadgroup);
    float mx = l[0];
    for (int e = 1; e < n; e++) mx = l[e] > mx ? l[e] : mx;
    for (int e = lid; e < n; e += nt)
        p[e] = gating == 0 ? exp(l[e] - mx) : gating == 1 ? 1.0f / (1.0f + exp(-l[e])) : l[e];
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float sum = 1.0f;
    if (gating == 0) {
        sum = 0.0f;
        for (int e = 0; e < n; e++) sum = sum + p[e];
    }
    for (int e = lid; e < n; e += nt) {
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
    if (gating == 2) k = k / tot;
    else if (norm != 0) k = k / (tot < 6.103515625e-05f ? 6.103515625e-05f : tot);
    for (int s = lid; s < used; s += nt) wt[s] = w[s] * k;
}

// `experts_pick` with a threadgroup of 64 a token.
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
    threadgroup float l[512];
    threadgroup float p[512];
    threadgroup float w[512];
    device int *id = ids + int(gid) * used;
    for (int e = int(lid); e < n; e += 64) l[e] = lg[int(gid) * n + e];
    // a slot no expert claims (only with a logit that is not a number) still names an expert
    for (int s = int(lid); s < used; s += 64) {
        id[s] = s;
        w[s] = 0.0f;
    }
    ex_pick(l, p, w, sel, id, wt + int(gid) * used, n, used, gating, has_sel, norm, as_type<float>(scale_bits), int(lid), 64);
}

// For one token the RMSNorm before the feed-forward, the product of an f32 router and the picks in one threadgroup of 8 SIMD
// groups: `y = x * w / rms(x)` (`dim` numbers, at most 4,096), the logits `rw y` of `n` experts (at most 256), then `ex_pick`.
kernel void experts_route(
    device const float *x [[buffer(0)]],
    device const float *nw [[buffer(1)]],
    device const float *rw [[buffer(2)]],
    device const float *sel [[buffer(3)]],
    device float *y [[buffer(4)]],
    device int *ids [[buffer(5)]],
    device float *wt [[buffer(6)]],
    constant int &dim [[buffer(7)]],
    constant int &eps_bits [[buffer(8)]],
    constant int &n [[buffer(9)]],
    constant int &used [[buffer(10)]],
    constant int &gating [[buffer(11)]],
    constant int &has_sel [[buffer(12)]],
    constant int &norm [[buffer(13)]],
    constant int &scale_bits [[buffer(14)]],
    uint lid [[thread_position_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]])
{
    threadgroup float v[4096];
    threadgroup float l[256];
    threadgroup float p[256];
    threadgroup float w[256];
    float ss = 0.0f;
    for (int j = int(lid); j < dim; j += 256) ss = fma(x[j], x[j], ss);
    ss = simd_sum(ss);
    if (lane == 0u) p[sg] = ss;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float tot = 0.0f;
    for (int i = 0; i < 8; i++) tot = tot + p[i];
    float k = 1.0f / sqrt(tot / float(dim) + as_type<float>(eps_bits));
    for (int j = int(lid); j < dim; j += 256) {
        float a = x[j] * k * nw[j];
        y[j] = a;
        v[j] = a;
    }
    for (int s = int(lid); s < used; s += 256) {
        ids[s] = s;
        w[s] = 0.0f;
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    for (int e = int(sg); e < n; e += 8) {
        float a = 0.0f;
        for (int j = int(lane) * 4; j < dim; j += 128) {
            float4 q = *(device const packed_float4 *)(rw + e * dim + j);
            a = a + ((q.x * v[j] + q.y * v[j + 1]) + (q.z * v[j + 2] + q.w * v[j + 3]));
        }
        a = simd_sum(a);
        if (lane == 0u) l[e] = a;
    }
    ex_pick(l, p, w, sel, ids, wt, n, used, gating, has_sel, norm, as_type<float>(scale_bits), int(lid), 256);
}

// How many of the `npick` picks are each expert's (`cnt`, `n` numbers), and after them how many each lane found (32 an expert).
// A SIMD group of 32 an expert, each lane a run of the picks.
kernel void experts_count(
    device const int *ids [[buffer(0)]],
    device int *cnt [[buffer(1)]],
    constant int &n [[buffer(2)]],
    constant int &npick [[buffer(3)]],
    uint e [[threadgroup_position_in_grid]],
    uint lane [[thread_index_in_simdgroup]])
{
    int run = (npick + 31) / 32, c = 0;
    for (int i = int(lane) * run; i < npick && i < (int(lane) + 1) * run; i++) c += ids[i] == int(e) ? 1 : 0;
    cnt[n + int(e) * 32 + int(lane)] = c;
    int all = simd_sum(c);
    if (lane == 0u) cnt[e] = all;
}

// The picks in the order of their experts (`ord`) and the tiles of `gemm_mx` over them, three numbers a tile: the expert, its
// first place in `ord` and the picks; a tile holds picks of one expert only. `tl` has room for `nbig` tiles of up to `bm` picks
// and `ts` for `nsmall` of up to `sm`. An expert's picks fill big tiles; of what is left more than `bm - sm` take one more, and
// fewer take small ones (`sm` of `bm`: big tiles alone). In either list the tiles past the last have no picks. A SIMD group of
// 32 an expert, its lanes the runs of `experts_count`, and one for the empty tiles.
static inline int2 ex_tiles(int c, int bm, int sm) {
    int big = sm >= bm ? (c + bm - 1) / bm : (c + sm - 1) / bm;
    int rest = c - big * bm;
    return int2(big, rest > 0 ? (rest + sm - 1) / sm : 0);
}
kernel void experts_tiles(
    device const int *ids [[buffer(0)]],
    device const int *cnt [[buffer(1)]],
    device int *ord [[buffer(2)]],
    device int *tl [[buffer(3)]],
    device int *ts [[buffer(4)]],
    constant int &n [[buffer(5)]],
    constant int &npick [[buffer(6)]],
    constant int &bm [[buffer(7)]],
    constant int &sm [[buffer(8)]],
    constant int &nbig [[buffer(9)]],
    constant int &nsmall [[buffer(10)]],
    uint g [[threadgroup_position_in_grid]],
    uint lid [[thread_index_in_simdgroup]])
{
    int e = int(g), lane = int(lid), at = 0, t = 0, u = 0;
    for (int j = lane; j < e; j += 32) {
        int2 k = ex_tiles(cnt[j], bm, sm);
        at += cnt[j];
        t += k.x;
        u += k.y;
    }
    at = simd_sum(at);
    t = simd_sum(t);
    u = simd_sum(u);
    if (e == n) {
        for (int k = t + lane; k < nbig; k += 32) tl[3 * k] = tl[3 * k + 1] = tl[3 * k + 2] = 0;
        for (int k = u + lane; k < nsmall; k += 32) ts[3 * k] = ts[3 * k + 1] = ts[3 * k + 2] = 0;
        return;
    }
    int c = cnt[e], run = (npick + 31) / 32, k = at;
    for (int l = 0; l < lane; l++) k += cnt[n + e * 32 + l];
    for (int q = lane * run; q < npick && q < (lane + 1) * run; q++)
        if (ids[q] == e) ord[k++] = q;
    int2 m = ex_tiles(c, bm, sm);
    for (int q = lane; q < m.x + m.y; q += 32) {
        bool big = q < m.x;
        int first = big ? q * bm : m.x * bm + (q - m.x) * sm, most = big ? bm : sm;
        device int *o = big ? tl + 3 * (t + q) : ts + 3 * (u + q - m.x);
        o[0] = e;
        o[1] = at + first;
        o[2] = c - first < most ? c - first : most;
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
// inputs `x` (`XT` half), else f32. The parts of the gate's and then the up product's row are one list, and in the down product
// those of all the picks' rows; lane `l` takes parts `l`, `l + 32`, ... of it, one a call (the stride `EX_ONE` is past every
// row's end), so the lanes are all at work at once however short a row is.
#define EX_ONE (1 << 24)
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
    for (int r = 0; r < RPS; r++) g[r] = v[r] = 0.0f;                                                                 \
    device const uchar *pg = wg + (ulong)(row + goff) * (ulong)(nb * BB);                                             \
    device const uchar *pu = wu + (ulong)(row + uoff) * (ulong)(nb * BB);                                             \
    for (int q = int(lane); q < 2 * nb * PB; q += 32) {                                                               \
        bool up = q >= nb * PB;                                                                                       \
        float d[RPS];                                                                                                 \
        LANEFN(up ? pu : pg, xt, XH, ffn, nb, r0, up ? q - nb * PB : q, EX_ONE, d);                                   \
        for (int r = 0; r < RPS; r++) {                                                                               \
            g[r] += up ? 0.0f : d[r];                                                                                 \
            v[r] += up ? d[r] : 0.0f;                                                                                 \
        }                                                                                                             \
    }                                                                                                                 \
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
    for (int q = int(lane); q < used * np; q += 32) {                                                                 \
        int k = t * used + q / np;                                                                                    \
        float d[RPS];                                                                                                 \
        LANEFN(w + (ulong)(ids[k] * dim) * (ulong)(nb * BB), a + k * ffn, 1, dim, nb, r0, q % np, EX_ONE, d);         \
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
