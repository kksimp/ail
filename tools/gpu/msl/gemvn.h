// RMSNorm folded into the half-activation product (ADR 1456 follow-up): `gemv_u4h_rms` is `rms_h` then `gemv_u4h` in one
// dispatch. Each threadgroup recomputes the norm's sum of squares in `rms_h`'s exact order (its 256 threads mapped onto this
// threadgroup's `32 * GEMVH_NSG`, each SIMD group's `simd_sum` over the same lanes), writes `half(x[j] * k * w[j])` for every
// column to threadgroup memory, and runs `gemv_u4h`'s loop on it: the bits of the two dispatches it replaces.
// Buffers: 0 weights, 1 `x` (`f32`, `n` numbers), 2 `sc`, 3 `bi`, 4 `res`, 5 `out`, 6 `nw` (the norm's weights, `f32`).
// Constants: 7 rows, 8 groups, 9 rb, 10 sfmt, 11 has_res, 12 eps_bits. `n` is `groups * 64`, at most `GEMVN_MAXN`; `32 * GEMVH_NSG`
// divides 256.
#ifndef GEMVN_MAXN
#define GEMVN_MAXN 2048
#endif
#ifdef __METAL_VERSION__
// `gemv_u4h`'s loop over the half-precision activations `xs` in threadgroup memory.
static inline void gemvn_rows(
    device const uchar *w,
    threadgroup const half *xs,
    device const ushort *sc,
    device const ushort *bi,
    device const float *res,
    device float *out,
    int rows,
    int groups,
    int rb,
    int sfmt,
    int has_res,
    uint tg,
    uint sg,
    uint lane) {
    int row0 = (int(tg) * GEMVH_NSG + int(sg)) * GEMVH_RPS;
    if (row0 >= rows) return;
    threadgroup const half4 *x4 = (threadgroup const half4 *)xs;
    float part_r[GEMVH_RPS];
    for (int r = 0; r < GEMVH_RPS; r++) part_r[r] = 0.0f;
    for (int g = int(lane); g < groups; g += 32) {
        uint4 wv[GEMVH_RPS][2];
        ushort sv[GEMVH_RPS], bv[GEMVH_RPS];
        for (int r = 0; r < GEMVH_RPS; r++) {
            int row = row0 + r < rows ? row0 + r : rows - 1;
            device const uint4 *wp = (device const uint4 *)(w + ulong(row) * ulong(rb) + ulong(g) * 32ul);
            wv[r][0] = wp[0];
            wv[r][1] = wp[1];
            sv[r] = sc[row * groups + g];
            bv[r] = bi[row * groups + g];
        }
        float4 lo[8], hi[8];
        for (int q = 0; q < 8; q++) {
            float4 u0 = float4(x4[g * 16 + 2 * q]);
            float4 u1 = float4(x4[g * 16 + 2 * q + 1]);
            lo[q] = float4(u0.x, u0.z, u1.x, u1.z);
            hi[q] = float4(u0.y, u0.w, u1.y, u1.w);
        }
        float4 sx4 = float4(0.0f);
        for (int q = 0; q < 8; q++) sx4 += lo[q] + hi[q];
        float sumx = (sx4.x + sx4.y) + (sx4.z + sx4.w);
        for (int r = 0; r < GEMVH_RPS; r++) {
            float4 a = float4(0.0f);
            for (int e = 0; e < 2; e++) {
                uint4 v = wv[r][e];
                a = fma(float4(as_type<uchar4>(v.x & 0x0F0F0F0Fu)), lo[4 * e], a);
                a = fma(float4(as_type<uchar4>(v.y & 0x0F0F0F0Fu)), lo[4 * e + 1], a);
                a = fma(float4(as_type<uchar4>(v.z & 0x0F0F0F0Fu)), lo[4 * e + 2], a);
                a = fma(float4(as_type<uchar4>(v.w & 0x0F0F0F0Fu)), lo[4 * e + 3], a);
                a = fma(float4(as_type<uchar4>((v.x >> 4) & 0x0F0F0F0Fu)), hi[4 * e], a);
                a = fma(float4(as_type<uchar4>((v.y >> 4) & 0x0F0F0F0Fu)), hi[4 * e + 1], a);
                a = fma(float4(as_type<uchar4>((v.z >> 4) & 0x0F0F0F0Fu)), hi[4 * e + 2], a);
                a = fma(float4(as_type<uchar4>((v.w >> 4) & 0x0F0F0F0Fu)), hi[4 * e + 3], a);
            }
            float d = (a.x + a.y) + (a.z + a.w);
            part_r[r] = fma(gemv_scale(sv[r], sfmt), d, fma(gemv_scale(bv[r], sfmt), sumx, part_r[r]));
        }
    }
    for (int r = 0; r < GEMVH_RPS; r++) {
        float t = simd_sum(part_r[r]);
        if (lane == 0 && row0 + r < rows) out[row0 + r] = has_res != 0 ? res[row0 + r] + t : t;
    }
}

kernel void gemv_u4h_rms(
    device const uchar *w [[buffer(0)]],
    device const float *x [[buffer(1)]],
    device const ushort *sc [[buffer(2)]],
    device const ushort *bi [[buffer(3)]],
    device const float *res [[buffer(4)]],
    device float *out [[buffer(5)]],
    device const float *nw [[buffer(6)]],
    constant int &rows [[buffer(7)]],
    constant int &groups [[buffer(8)]],
    constant int &rb [[buffer(9)]],
    constant int &sfmt [[buffer(10)]],
    constant int &has_res [[buffer(11)]],
    constant int &eps_bits [[buffer(12)]],
    uint tg [[threadgroup_position_in_grid]],
    uint lid [[thread_position_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    const int T = 32 * GEMVH_NSG;
    threadgroup float part[8];
    threadgroup half xs[GEMVN_MAXN];
    int n = groups * 64;
    // rms_h: virtual thread v = lid + T * m sums j = v, v + 256, ...; its SIMD group is v / 32
    for (int m = 0; m < 256 / T; m++) {
        int v = int(lid) + T * m;
        float ss = 0.0f;
        for (int j = v; j < n; j += 256) ss = fma(x[j], x[j], ss);
        ss = simd_sum(ss);
        if (lane == 0) part[v / 32] = ss;
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float tot = 0.0f;
    for (int i = 0; i < 8; i++) tot += part[i];
    float k = 1.0f / sqrt(tot / float(n) + as_type<float>(eps_bits));
    for (int j = int(lid); j < n; j += T) xs[j] = half(x[j] * k * nw[j]);
    threadgroup_barrier(mem_flags::mem_threadgroup);
    gemvn_rows(w, xs, sc, bi, res, out, rows, groups, rb, sfmt, has_res, tg, sg, lane);
}

// The sum of an attention's blocks (`attn_sum_h`) folded into the output projection: each threadgroup sums the blocks of every
// head number in `attn_sum_h`'s order into threadgroup memory, then runs `gemv_u4h`'s loop on it. Buffers: 0 weights, 1 `scr` (the
// attention scratch), 2 `sc`, 3 `bi`, 4 `res`, 5 `out`. Constants: 6 rows, 7 groups, 8 rb, 9 sfmt, 10 has_res, 11 n (positions),
// 12 hd, 13 maxn. `groups * 64` is the heads times `hd`, at most `GEMVN_MAXN`.
kernel void gemv_u4h_asum(
    device const uchar *w [[buffer(0)]],
    device const float *scr [[buffer(1)]],
    device const ushort *sc [[buffer(2)]],
    device const ushort *bi [[buffer(3)]],
    device const float *res [[buffer(4)]],
    device float *out [[buffer(5)]],
    constant int &rows [[buffer(6)]],
    constant int &groups [[buffer(7)]],
    constant int &rb [[buffer(8)]],
    constant int &sfmt [[buffer(9)]],
    constant int &has_res [[buffer(10)]],
    constant int &n [[buffer(11)]],
    constant int &hd [[buffer(12)]],
    constant int &maxn [[buffer(13)]],
    uint tg [[threadgroup_position_in_grid]],
    uint lid [[thread_position_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    const int T = 32 * GEMVH_NSG;
    threadgroup half xs[GEMVN_MAXN];
    int nbm = (maxn + 15) / 16;
    int nb = (n + 15) / 16;
    for (int i = int(lid); i < groups * 64; i += T) {
        int f = i % hd;
        int h = i / hd;
        device const float *s = scr + h * (maxn + hd * nbm) + maxn + f * nbm;
        float o = 0.0f;
        for (int j = 0; j < nb; j++) o = o + s[j];
        xs[i] = half(o);
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    gemvn_rows(w, xs, sc, bi, res, out, rows, groups, rb, sfmt, has_res, tg, sg, lane);
}
#endif
