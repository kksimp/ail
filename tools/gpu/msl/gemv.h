// The fast float product of an MLX 4-bit matrix by one `f32` vector (std.gpu.52): the weights are dequantised in registers and
// multiplied by the activations in single precision with fused multiply-adds, the way the quantised matrix-vector kernels of
// other GPU inference engines work. No activation packing, no integer sums, no fold: the output is `out[row] = dot` (plus
// `res[row]` where `has_res`), the bias of a row is not added here (the kernel that uses it adds it).
//
// It is an opt-in mode and not a profile: the order of the sums is the GPU's own (a SIMD group's lanes take chunks of a row and
// `simd_sum` adds the lanes), so its bits are not the CPU reference's and may differ between GPU families. The exact integer modes
// stay as the options that give those bits.
//
// Layout (MLX): a row has `rb` bytes; the group `g` of `gb` bytes at `g * gb` holds `2 * gb` consecutive columns, byte `j` of the
// group the column `2 * j` in its low nibble and `2 * j + 1` in its high one. (The integer kernels read the same bytes against
// activations the packing has put even columns first; here the activations stay in column order.) Weight = scale * nibble + bias, with the
// half-precision (`sfmt` 0) or bfloat16 (`sfmt` 1) scale and bias of (row, group) at `row * groups + g`.
//
// Work: a SIMD group of 32 threads makes `GEMV_RPS` rows; a thread takes 16-byte chunks of a row (32 weights, 32 consecutive columns), `c = lane, lane + 32, ...`, reads the 32 consecutive activations once and uses them for every row,
// and reads the 16 weight bytes of each row as one 128-bit load, so the 32 lanes read 512 contiguous bytes of a row at a time. A
// threadgroup has `GEMV_NSG` SIMD groups. `gb` is a multiple of 16.
#ifndef GEMV_H
#define GEMV_H
#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#endif
#ifndef GEMV_RPS
#define GEMV_RPS 4
#endif
#ifndef GEMV_UNROLL
#define GEMV_UNROLL 1
#endif
#ifndef GEMV_NSG
#define GEMV_NSG 2
#endif

static inline float gemv_scale(ushort h, int sfmt) {
    return sfmt == 1 ? as_type<float>(uint(h) << 16) : float(as_type<half>(h));
}

// The sum, over the chunks `c = lane, lane + 32, ...` of the row's `nchunk`, of the chunk's contribution to the dot product of
// `GEMV_RPS` rows from `row0` (a row past `rows` repeats the last one and its sum is not stored). Returns the lane's partial sums.
static inline void gemv_lane(
    device const uchar *w,
    device const float4 *x4,
    device const ushort *sc,
    device const ushort *bi,
    int rows,
    int groups,
    int rb,
    int gb,
    int sfmt,
    int row0,
    int lane,
    thread float *part) {
    int cpg = gb / 16;
    int nchunk = groups * cpg;
    for (int r = 0; r < GEMV_RPS; r++) part[r] = 0.0f;
    for (int cb = lane; cb < nchunk; cb += 32 * GEMV_UNROLL) {
        // every weight load of the iteration is issued before the first multiply: `GEMV_UNROLL` chunks and `GEMV_RPS` rows of loads in flight
        uint4 v[GEMV_UNROLL][GEMV_RPS];
        for (int u = 0; u < GEMV_UNROLL; u++) {
            int c = cb + 32 * u;
            if (c < nchunk) {
                int g = c / cpg;
                int h = c - g * cpg;
                for (int r = 0; r < GEMV_RPS; r++) {
                    int row = row0 + r < rows ? row0 + r : rows - 1;
                    v[u][r] = *(device const uint4 *)(w + ulong(row) * ulong(rb) + ulong(g) * ulong(gb) + ulong(16 * h));
                }
            }
        }
        for (int u = 0; u < GEMV_UNROLL; u++) {
            int c = cb + 32 * u;
            if (c < nchunk) {
                int g = c / cpg;
                int h = c - g * cpg;
                int col = g * 2 * gb + 32 * h;
                device const float4 *xp = x4 + col / 4;
                float4 u0 = xp[0], u1 = xp[1], u2 = xp[2], u3 = xp[3], u4 = xp[4], u5 = xp[5], u6 = xp[6], u7 = xp[7];
                // byte j of the chunk holds columns 2j (low nibble) and 2j + 1 (high): the even columns of each four bytes and the odd ones
                float4 l0 = float4(u0.x, u0.z, u1.x, u1.z), h0 = float4(u0.y, u0.w, u1.y, u1.w);
                float4 l1 = float4(u2.x, u2.z, u3.x, u3.z), h1 = float4(u2.y, u2.w, u3.y, u3.w);
                float4 l2 = float4(u4.x, u4.z, u5.x, u5.z), h2 = float4(u4.y, u4.w, u5.y, u5.w);
                float4 l3 = float4(u6.x, u6.z, u7.x, u7.z), h3 = float4(u6.y, u6.w, u7.y, u7.w);
                float4 sx4 = (l0 + l1) + (l2 + l3) + ((h0 + h1) + (h2 + h3));
                float sumx = (sx4.x + sx4.y) + (sx4.z + sx4.w);
                for (int r = 0; r < GEMV_RPS; r++) {
                    int row = row0 + r < rows ? row0 + r : rows - 1;
                    uint4 wv = v[u][r];
                    float4 a = float4(as_type<uchar4>(wv.x & 0x0F0F0F0Fu)) * l0;
                    a = fma(float4(as_type<uchar4>(wv.y & 0x0F0F0F0Fu)), l1, a);
                    a = fma(float4(as_type<uchar4>(wv.z & 0x0F0F0F0Fu)), l2, a);
                    a = fma(float4(as_type<uchar4>(wv.w & 0x0F0F0F0Fu)), l3, a);
                    a = fma(float4(as_type<uchar4>((wv.x >> 4) & 0x0F0F0F0Fu)), h0, a);
                    a = fma(float4(as_type<uchar4>((wv.y >> 4) & 0x0F0F0F0Fu)), h1, a);
                    a = fma(float4(as_type<uchar4>((wv.z >> 4) & 0x0F0F0F0Fu)), h2, a);
                    a = fma(float4(as_type<uchar4>((wv.w >> 4) & 0x0F0F0F0Fu)), h3, a);
                    float d = (a.x + a.y) + (a.z + a.w);
                    float s = gemv_scale(sc[row * groups + g], sfmt);
                    float b = gemv_scale(bi[row * groups + g], sfmt);
                    part[r] = fma(s, d, fma(b, sumx, part[r]));
                }
            }
        }
    }
}

#ifdef __METAL_VERSION__
// Buffers: 0 weights, 1 `x` (`f32`, `groups * 2 * gb` numbers), 2 `sc`, 3 `bi` (16-bit scales and biases, `rows * groups` each),
// 4 `res`, 5 `out`. Constants: 6 rows, 7 groups, 8 rb, 9 gb, 10 sfmt, 11 has_res. A threadgroup is `GEMV_NSG` SIMD groups of 32
// threads, `GEMV_NSG * GEMV_RPS` rows.
kernel void gemv_u4f(
    device const uchar *w [[buffer(0)]],
    device const float4 *x4 [[buffer(1)]],
    device const ushort *sc [[buffer(2)]],
    device const ushort *bi [[buffer(3)]],
    device const float *res [[buffer(4)]],
    device float *out [[buffer(5)]],
    constant int &rows [[buffer(6)]],
    constant int &groups [[buffer(7)]],
    constant int &rb [[buffer(8)]],
    constant int &gb [[buffer(9)]],
    constant int &sfmt [[buffer(10)]],
    constant int &has_res [[buffer(11)]],
    uint tg [[threadgroup_position_in_grid]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    int row0 = (int(tg) * GEMV_NSG + int(sg)) * GEMV_RPS;
    if (row0 >= rows) return;
    float part[GEMV_RPS];
    gemv_lane(w, x4, sc, bi, rows, groups, rb, gb, sfmt, row0, int(lane), part);
    for (int r = 0; r < GEMV_RPS; r++) {
        float t = simd_sum(part[r]);
        if (lane == 0 && row0 + r < rows) out[row0 + r] = has_res != 0 ? res[row0 + r] + t : t;
    }
}
#endif

// ---- Half-precision activations (std.gpu.52, `planes` -1): the same product with `x` as half-precision numbers, which halves the
// activation reads, and a whole 64-column group (32 weight bytes of each row, two 128-bit loads, one scale and one bias load) a lane.
// `gb` must be 32 (a group of 64). Buffers as `gemv_u4f`, 1 `x` (half, `groups * 64` numbers). A SIMD group makes `GEMVH_RPS` rows, a
// threadgroup `GEMVH_NSG` SIMD groups.
#ifndef GEMVH_RPS
#define GEMVH_RPS 4
#endif
#ifndef GEMVH_NSG
#define GEMVH_NSG 4
#endif
#ifdef __METAL_VERSION__
kernel void gemv_u4h(
    device const uchar *w [[buffer(0)]],
    device const half4 *x4 [[buffer(1)]],
    device const ushort *sc [[buffer(2)]],
    device const ushort *bi [[buffer(3)]],
    device const float *res [[buffer(4)]],
    device float *out [[buffer(5)]],
    constant int &rows [[buffer(6)]],
    constant int &groups [[buffer(7)]],
    constant int &rb [[buffer(8)]],
    constant int &gb [[buffer(9)]],
    constant int &sfmt [[buffer(10)]],
    constant int &has_res [[buffer(11)]],
    uint tg [[threadgroup_position_in_grid]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    int row0 = (int(tg) * GEMVH_NSG + int(sg)) * GEMVH_RPS;
    if (row0 >= rows) return;
    float part[GEMVH_RPS];
    for (int r = 0; r < GEMVH_RPS; r++) part[r] = 0.0f;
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
            part[r] = fma(gemv_scale(sv[r], sfmt), d, fma(gemv_scale(bv[r], sfmt), sumx, part[r]));
        }
    }
    for (int r = 0; r < GEMVH_RPS; r++) {
        float t = simd_sum(part[r]);
        if (lane == 0 && row0 + r < rows) out[row0 + r] = has_res != 0 ? res[row0 + r] + t : t;
    }
}

// The producers of the half-precision activations: RMSNorm of `n` numbers (one threadgroup of 256, `x[i] * k * w[i]`,
// k = 1 / sqrt(mean square + eps)), SwiGLU of a stacked gate and up product, and the sum of an attention's blocks. They write halves;
// the sums are in the GPU's order (this is the fast mode, not the f32 profile).
kernel void rms_h(
    device const float *x [[buffer(0)]],
    device const float *w [[buffer(1)]],
    device half *y [[buffer(2)]],
    constant int &n [[buffer(3)]],
    constant int &eps_bits [[buffer(4)]],
    uint lid [[thread_position_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    threadgroup float part[8];
    float ss = 0.0f;
    for (int j = int(lid); j < n; j += 256) ss = fma(x[j], x[j], ss);
    ss = simd_sum(ss);
    if (lane == 0) part[sg] = ss;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float tot = 0.0f;
    for (int i = 0; i < 8; i++) tot += part[i];
    float k = 1.0f / sqrt(tot / float(n) + as_type<float>(eps_bits));
    for (int j = int(lid); j < n; j += 256) y[j] = half(x[j] * k * w[j]);
}

kernel void swiglu_h(
    device const float *gu [[buffer(0)]],
    device half *out [[buffer(1)]],
    constant int &n [[buffer(2)]],
    uint i [[thread_position_in_grid]]) {
    float g = gu[i];
    out[i] = half(g / (1.0f + exp(-g)) * gu[uint(n) + i]);
}

// The `GEMVH_RPS` sums of the rows `rowof` of a half-activation product, each exactly as `gemv_u4h` makes it (the same loads, the
// same order of multiply-adds and the same `simd_sum`), for the kernels below that fuse a product with the job after it (ADR 1454).
static inline void gemvh_rows(
    device const uchar *w,
    device const half4 *x4,
    device const ushort *sc,
    device const ushort *bi,
    int groups,
    int rb,
    int sfmt,
    thread const int *rowof,
    uint lane,
    thread float *t) {
    float part[GEMVH_RPS];
    for (int r = 0; r < GEMVH_RPS; r++) part[r] = 0.0f;
    for (int g = int(lane); g < groups; g += 32) {
        uint4 wv[GEMVH_RPS][2];
        ushort sv[GEMVH_RPS], bv[GEMVH_RPS];
        for (int r = 0; r < GEMVH_RPS; r++) {
            int row = rowof[r];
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
            part[r] = fma(gemv_scale(sv[r], sfmt), d, fma(gemv_scale(bv[r], sfmt), sumx, part[r]));
        }
    }
    for (int r = 0; r < GEMVH_RPS; r++) t[r] = simd_sum(part[r]);
}

// The stacked gate and up product with SwiGLU on its output (ADR 1454): a SIMD group makes the `GEMVH_RPS / 2` gate rows from
// `i0` and the up rows `n` further, and lane 0 writes the f32 sums to `gu` (as the product would) and `half(silu(g) * u)` to `out`
// (as `swiglu_h` would), so the bits are those of the two dispatches it replaces.
// Buffers: 0 weights (2n rows), 1 `x` (half), 2 `sc`, 3 `bi`, 4 `gu` (2n `f32`), 5 `out` (n halves). Constants: 6 n, 7 groups,
// 8 rb, 9 sfmt. `n` is a multiple of `GEMVH_RPS / 2`.
kernel void gemv_u4h_swiglu(
    device const uchar *w [[buffer(0)]],
    device const half4 *x4 [[buffer(1)]],
    device const ushort *sc [[buffer(2)]],
    device const ushort *bi [[buffer(3)]],
    device float *gu [[buffer(4)]],
    device half *out [[buffer(5)]],
    constant int &n [[buffer(6)]],
    constant int &groups [[buffer(7)]],
    constant int &rb [[buffer(8)]],
    constant int &sfmt [[buffer(9)]],
    uint tg [[threadgroup_position_in_grid]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    const int H = GEMVH_RPS / 2;
    int i0 = (int(tg) * GEMVH_NSG + int(sg)) * H;
    if (i0 >= n) return;
    int rowof[GEMVH_RPS];
    for (int r = 0; r < GEMVH_RPS; r++) rowof[r] = r < H ? i0 + r : n + i0 + (r - H);
    float t[GEMVH_RPS];
    gemvh_rows(w, x4, sc, bi, groups, rb, sfmt, rowof, lane, t);
    if (lane == 0) {
        for (int r = 0; r < GEMVH_RPS; r++) gu[rowof[r]] = t[r];
        for (int r = 0; r < H; r++) {
            float g = t[r];
            out[i0 + r] = half(g / (1.0f + exp(-g)) * t[H + r]);
        }
    }
}

// The stacked q, k, v product with the bias, RoPE and the cache write of `rope_qkv_f32` (layer32.h) on its output (ADR 1454): a
// SIMD group makes the `GEMVH_RPS / 2` rotation pairs (rows j and j + hd / 2 of a head) from pair `u0`, and for a key head also
// the value rows of the same places. Lane 0 writes what the product and `rope_qkv_f32` would leave: q rotated (with the bias) in
// `qkv`, k and v as the product made them (no bias) in `qkv`, the rotated key and the value at `pos` of the caches as halves.
// Buffers: 0 weights (nh * hd + 2 * kw rows), 1 `x` (half), 2 `sc`, 3 `bi`, 4 `qkv` (f32), 5 `cs`, 6 `sn`, 7 `kc`, 8 `vc`,
// 9 `bias`. Constants: 10 hd, 11 pos, 12 nh, 13 kw (key heads * hd), 14 has_bias, 15 groups, 16 rb, 17 sfmt. hd / 2 is a
// multiple of `GEMVH_RPS / 2`.
kernel void gemv_u4h_rope(
    device const uchar *w [[buffer(0)]],
    device const half4 *x4 [[buffer(1)]],
    device const ushort *sc [[buffer(2)]],
    device const ushort *bi [[buffer(3)]],
    device float *qkv [[buffer(4)]],
    device const float *cs [[buffer(5)]],
    device const float *sn [[buffer(6)]],
    device ushort *kc [[buffer(7)]],
    device ushort *vc [[buffer(8)]],
    device const float *bias [[buffer(9)]],
    constant int &hd [[buffer(10)]],
    constant int &pos [[buffer(11)]],
    constant int &nh [[buffer(12)]],
    constant int &kw [[buffer(13)]],
    constant int &has_bias [[buffer(14)]],
    constant int &groups [[buffer(15)]],
    constant int &rb [[buffer(16)]],
    constant int &sfmt [[buffer(17)]],
    uint tg [[threadgroup_position_in_grid]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    const int H = GEMVH_RPS / 2;
    int half_ = hd / 2;
    int u0 = (int(tg) * GEMVH_NSG + int(sg)) * H;
    int nkv = kw / hd;
    if (u0 >= (nh + nkv) * half_) return;
    int h = u0 / half_;
    int j0 = u0 % half_;
    int b = h * hd;
    int rowof[GEMVH_RPS];
    for (int r = 0; r < GEMVH_RPS; r++) rowof[r] = r < H ? b + j0 + r : b + j0 + (r - H) + half_;
    float t[GEMVH_RPS];
    gemvh_rows(w, x4, sc, bi, groups, rb, sfmt, rowof, lane, t);
    float tv[GEMVH_RPS];
    if (h >= nh) {
        int vrow[GEMVH_RPS];
        for (int r = 0; r < GEMVH_RPS; r++) vrow[r] = rowof[r] + kw;
        gemvh_rows(w, x4, sc, bi, groups, rb, sfmt, vrow, lane, tv);
    }
    if (lane == 0) {
        for (int r = 0; r < H; r++) {
            int j = j0 + r;
            float a = t[r];
            float c = t[H + r];
            if (h >= nh) {
                qkv[b + j] = a;
                qkv[b + j + half_] = c;
                qkv[b + kw + j] = tv[r];
                qkv[b + kw + j + half_] = tv[H + r];
            }
            if (has_bias != 0) {
                a = a + bias[b + j];
                c = c + bias[b + j + half_];
            }
            float r0 = a * cs[j] - c * sn[j];
            float r1 = c * cs[j] + a * sn[j];
            if (h < nh) {
                qkv[b + j] = r0;
                qkv[b + j + half_] = r1;
            } else {
                int kb = b - nh * hd;
                float v0 = tv[r];
                float v1 = tv[H + r];
                if (has_bias != 0) {
                    v0 = v0 + bias[b + kw + j];
                    v1 = v1 + bias[b + kw + j + half_];
                }
                kc[pos * kw + kb + j] = as_type<ushort>(half(r0));
                kc[pos * kw + kb + j + half_] = as_type<ushort>(half(r1));
                vc[pos * kw + kb + j] = as_type<ushort>(half(v0));
                vc[pos * kw + kb + j + half_] = as_type<ushort>(half(v1));
            }
        }
    }
}

// The argmax of `n` logits in two dispatches (ADR 1454) instead of one threadgroup over all of them: `argmax_part_h` with T
// threadgroups of 256 writes each threadgroup's best value to `part[tg]` and its index to `part[256 + tg]` (as int bits);
// `argmax_last_h`, one threadgroup of 256, reduces the T of them into `out[0]`. Ties go to the lower index, so for logits with
// no NaN the token is that of `argmax_f32`. T is at most 256.
static inline void argmax_take(thread float &v, thread int &i, float ov, int oi) {
    if (ov > v || (ov == v && oi < i)) { v = ov; i = oi; }
}

static inline void argmax_tg(thread float &v, thread int &i, uint lid, uint sg, uint lane, threadgroup float *tv, threadgroup int *ti) {
    for (ushort o = 16; o > 0; o /= 2) argmax_take(v, i, simd_shuffle_down(v, o), simd_shuffle_down(i, o));
    if (lane == 0) { tv[sg] = v; ti[sg] = i; }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (lid == 0) {
        for (int k = 1; k < 8; k++) argmax_take(v, i, tv[k], ti[k]);
    }
}

kernel void argmax_part_h(
    device const float *x [[buffer(0)]],
    device float *part [[buffer(1)]],
    constant int &n [[buffer(2)]],
    uint tg [[threadgroup_position_in_grid]],
    uint ntg [[threadgroups_per_grid]],
    uint lid [[thread_position_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    threadgroup float tv[8];
    threadgroup int ti[8];
    float v = -INFINITY;
    int i = n;
    for (int j = int(tg) * 256 + int(lid); j < n; j += int(ntg) * 256) argmax_take(v, i, x[j], j);
    argmax_tg(v, i, lid, sg, lane, tv, ti);
    if (lid == 0) {
        part[tg] = v;
        part[256 + tg] = as_type<float>(i);
    }
}

kernel void argmax_last_h(
    device const float *part [[buffer(0)]],
    device int *out [[buffer(1)]],
    constant int &t [[buffer(2)]],
    uint lid [[thread_position_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    threadgroup float tv[8];
    threadgroup int ti[8];
    float v = -INFINITY;
    int i = 0x7fffffff;
    if (int(lid) < t) { v = part[lid]; i = as_type<int>(part[256 + lid]); }
    argmax_tg(v, i, lid, sg, lane, tv, ti);
    if (lid == 0) out[0] = i;
}

kernel void attn_sum_h(
    device const float *sc [[buffer(0)]],
    device half *out [[buffer(1)]],
    constant int &n [[buffer(2)]],
    constant int &hd [[buffer(3)]],
    constant int &maxn [[buffer(4)]],
    uint i [[thread_position_in_grid]]) {
    int nbm = (maxn + 15) / 16;
    int f = int(i) % hd;
    int h = int(i) / hd;
    device const float *s = sc + h * (maxn + hd * nbm) + maxn + f * nbm;
    float o = 0.0f;
    int nb = (n + 15) / 16;
    for (int j = 0; j < nb; j++) o = o + s[j];
    out[i] = half(o);
}
#endif
#endif
