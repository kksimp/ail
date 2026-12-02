// A sweep form of the fast float product with half-precision activations (std.gpu.52, issue 2099): an MLX 4-bit matrix
// (group 64, `rb` bytes a row, 16-bit scales and biases at `row * groups + g`) by `x` (half, `2 * rb` numbers), `out[row]` the dot
// product plus `res[row]` where `has_res`. Bench only (tools/gpu/layer/streambench.ail): the shape that reads fastest goes into
// gemv.h.
//
// Shape: a SIMD group makes `S_RPS` rows. A lane reads `S_LB` bytes (4, 8 or 16; one load) of each of its rows an iteration, the
// 32 lanes a contiguous `32 * S_LB` bytes of each row, so a thread makes a short run of loads. `S_KS` SIMD groups of a threadgroup
// split the same rows (each takes every `S_KS`-th stretch of `32 * S_LB` bytes) and add their sums in threadgroup memory, which
// shortens the run again; a threadgroup has `S_NSG` SIMD groups, `S_NSG / S_KS` sets of rows. No unrolling: the loads of one
// iteration (one a row) are issued before its arithmetic.
#ifndef GEMVS_H
#define GEMVS_H
#include <metal_stdlib>
using namespace metal;
#ifndef S_LB
#define S_LB 8
#endif
#ifndef S_RPS
#define S_RPS 4
#endif
#ifndef S_NSG
#define S_NSG 4
#endif
#ifndef S_KS
#define S_KS 1
#endif
#define S_W (S_LB / 4)
#if S_LB == 4
typedef uint s_vec;
#define S_WORD(v, k) (v)
#elif S_LB == 8
typedef uint2 s_vec;
#define S_WORD(v, k) (v)[k]
#else
typedef uint4 s_vec;
#define S_WORD(v, k) (v)[k]
#endif

static inline float s_scale(ushort h, int sfmt) {
    return sfmt == 1 ? as_type<float>(uint(h) << 16) : float(as_type<half>(h));
}

// Buffers: 0 weights, 1 x (half), 2 scales, 3 biases, 4 res, 5 out. Constants: 6 rows, 7 groups, 8 rb, 9 sfmt, 10 has_res.
kernel void gemv_s(
    device const uchar *w [[buffer(0)]],
    device const half *x [[buffer(1)]],
    device const ushort *sc [[buffer(2)]],
    device const ushort *bi [[buffer(3)]],
    device const float *res [[buffer(4)]],
    device float *out [[buffer(5)]],
    constant int &rows [[buffer(6)]],
    constant int &groups [[buffer(7)]],
    constant int &rb [[buffer(8)]],
    constant int &sfmt [[buffer(9)]],
    constant int &has_res [[buffer(10)]],
    uint tg [[threadgroup_position_in_grid]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    int set = int(sg) / S_KS;
    int ks = int(sg) % S_KS;
    int row0 = (int(tg) * (S_NSG / S_KS) + set) * S_RPS;
    float part[S_RPS];
    for (int r = 0; r < S_RPS; r++) part[r] = 0.0f;
    if (row0 < rows) {
        ulong rofs[S_RPS];
        int ridx[S_RPS];
        for (int r = 0; r < S_RPS; r++) {
            int row = row0 + r < rows ? row0 + r : rows - 1;
            rofs[r] = ulong(row) * ulong(rb);
            ridx[r] = row * groups;
        }
        for (int off = (ks * 32 + int(lane)) * S_LB; off < rb; off += 32 * S_KS * S_LB) {
            s_vec wv[S_RPS];
            ushort sv[S_RPS], bv[S_RPS];
            int g = off >> 5;
            for (int r = 0; r < S_RPS; r++) {
                wv[r] = *(device const s_vec *)(w + rofs[r] + ulong(off));
                sv[r] = sc[ridx[r] + g];
                bv[r] = bi[ridx[r] + g];
            }
            float d[S_RPS];
            for (int r = 0; r < S_RPS; r++) d[r] = 0.0f;
            float sumx = 0.0f;
            for (int k = 0; k < S_W; k++) {
                // byte j holds the columns 2j (low nibble) and 2j + 1 (high); a word the 8 columns from `c`
                int c = 2 * off + 8 * k;
                float4 u0 = float4(*(device const half4 *)(x + c));
                float4 u1 = float4(*(device const half4 *)(x + c + 4));
                float4 lo = float4(u0.x, u0.z, u1.x, u1.z);
                float4 hi = float4(u0.y, u0.w, u1.y, u1.w);
                sumx += dot(lo + hi, float4(1.0f));
                for (int r = 0; r < S_RPS; r++) {
                    uint wd = S_WORD(wv[r], k);
                    d[r] += dot(float4(as_type<uchar4>(wd & 0x0F0F0F0Fu)), lo)
                        + dot(float4(as_type<uchar4>((wd >> 4) & 0x0F0F0F0Fu)), hi);
                }
            }
            for (int r = 0; r < S_RPS; r++)
                part[r] = fma(s_scale(sv[r], sfmt), d[r], fma(s_scale(bv[r], sfmt), sumx, part[r]));
        }
    }
    for (int r = 0; r < S_RPS; r++) part[r] = simd_sum(part[r]);
#if S_KS > 1
    threadgroup float red[S_NSG][S_RPS];
    if (lane == 0)
        for (int r = 0; r < S_RPS; r++) red[sg][r] = part[r];
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (ks == 0 && lane == 0 && row0 < rows) {
        for (int r = 0; r < S_RPS; r++) {
            float t = 0.0f;
            for (int k = 0; k < S_KS; k++) t += red[set * S_KS + k][r];
            if (row0 + r < rows) out[row0 + r] = has_res != 0 ? res[row0 + r] + t : t;
        }
    }
#else
    if (lane == 0)
        for (int r = 0; r < S_RPS; r++)
            if (row0 + r < rows) out[row0 + r] = has_res != 0 ? res[row0 + r] + part[r] : part[r];
#endif
}
#endif
