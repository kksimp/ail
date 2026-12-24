// The tile that std.gpu.dense (std.gpu.68) and the 2-D product of std.gpu.conv (std.gpu.69) share, pasted into their sources by
// tools/gpu/gen_dense_msl.py and gen_conv_msl.py where they say `#include "tile.h"`: its shape and precision, the loads of
// 16- and 32-bit weights and the erf GELU. tile_begin.h, tile_step.h and tile_end.h are its three parts inside a kernel.
// Two forms of the arithmetic: SIMD-group matrices (4 SIMD groups, 32 columns a step), and with DN_PLAIN the one of convwin.h,
// for devices whose SIMD-group products are shuffles (kksimp/ail#2988): 256 threads as 16 x 16, thread (ty, tx) summing tokens
// ty + 16 i by rows tx + 16 j with plain fused multiply-adds, 8 columns a step (16 or 32 in smaller tiles). DN_PLAIN needs DN_SG 1 and DN_HALF 0.
// A third with DN_COOP (tilec_begin.h and so on, the 2-D convolution's; dense.h has densec.h): the 16 x 16 cooperative matrices of
// std.gpu.61, tensor cores on NVIDIA. 8 SIMD groups as 2 x 4, each with DN_BM / 32 x DN_BN / 64 matrices, DN_CK columns a step; needs DN_SG 1.
// Activations and weights are halves, sums f32; with DN_SPLIT an activation is two halves, its first 11 bits and the rest rounded, each with its product.
#include <metal_stdlib>
#include <metal_simdgroup_matrix>
using namespace metal;

#ifndef DN_BF16
#define DN_BF16 0
#endif
// DN_F32 1: the weights are f32 (16 bits otherwise)
#ifndef DN_F32
#define DN_F32 0
#endif
#ifndef DN_HALF
#define DN_HALF 0
#endif
#ifndef DN_GELU
#define DN_GELU 0
#endif
#ifndef DN_BM
#define DN_BM 32
#endif
#ifndef DN_BN
#define DN_BN 64
#endif
#ifndef DN_WM
#define DN_WM 2
#endif
#ifndef DN_SG
#define DN_SG 0
#endif
#ifndef DN_PLAIN
#define DN_PLAIN 0
#endif
#ifndef DN_COOP
#define DN_COOP 0
#endif
#ifndef DN_SPLIT
#define DN_SPLIT 0
#endif
#ifndef DN_CK
#define DN_CK 32
#endif
// threads, and vectors of four columns a step
#if DN_PLAIN
#define DN_NT 256
#if DN_BM >= 128 || DN_BN >= 128
#define DN_KV 2
#elif DN_BM >= 64 || DN_BN >= 64
#define DN_KV 4
#else
#define DN_KV 8
#endif
#elif DN_COOP
#define DN_NT 256
#define DN_KV (DN_CK / 4)
#else
#define DN_NT 128
#define DN_KV 8
#endif
#define DN_WN (4 / DN_WM)
// accumulators a SIMD group along the tokens and the rows
#define DN_TM (DN_BM / (8 * DN_WM))
#define DN_TN (DN_BN / (8 * DN_WN))
// DN_COOP: a SIMD group's matrices along the tokens and the rows
#define DN_CM (DN_BM / 32)
#define DN_CN (DN_BN / 64)
// numbers a row of a tile: a step's columns and 8 unused
#define DN_LD (DN_KV * 4 + 8)
// vectors of four numbers a thread loads a step: activations (rounded up) and weights
#define DN_NX ((DN_BM * DN_KV + DN_NT - 1) / DN_NT)
#define DN_NW ((DN_BN * DN_KV + DN_NT - 1) / DN_NT)
// whether a thread's vector `e` of weights is in the tile: always, but for a plain tile of few rows
#if DN_BN * DN_KV % DN_NT == 0
#define DN_WIN(e) true
#else
#define DN_WIN(e) ((e) < DN_BN * DN_KV)
#endif
// DN_PLAIN: a thread's sums along the tokens and the rows, and the numbers from one column of a tile to the next
#define DN_RM (DN_BM / 16)
#define DN_RN (DN_BN / 16)
#define DN_PX (DN_BM + 4)
#define DN_PW (DN_BN + 4)
#if DN_HALF
#define DN_XT half
#define DN_XT4 half4
#else
#define DN_XT float
#define DN_XT4 float4
#endif
// the weights' tile: half where that is exact and the fragments are widened as they are loaded, or in half precision
#if DN_HALF || (!DN_BF16 && !DN_F32 && !DN_SG)
#define DN_WT half
#define DN_WT4 half4
#else
#define DN_WT float
#define DN_WT4 float4
#endif
// the fragments: float on Metal; under DN_SG the tile's own type (a half product is one tensor-core instruction on CUDA)
#if DN_SG && DN_HALF
#define DN_FM simdgroup_half8x8
#else
#define DN_FM simdgroup_float8x8
#endif
// threadgroup memory in floats: the tiles of a step or, under DN_SG, after the last step the tile's results
#if DN_PLAIN
#define DN_XOFF (DN_KV * 4 * DN_PX)
#define DN_SMEM (DN_XOFF + DN_KV * 4 * DN_PW)
#else
#define DN_XOFF ((DN_BM * DN_LD * sizeof(DN_XT) + 15) / 16 * 4)
#define DN_TILES (DN_XOFF + (DN_BN * DN_LD * sizeof(DN_WT) + 3) / 4)
#define DN_SMEM (DN_TILES > DN_BM * DN_BN ? DN_TILES : DN_BM * DN_BN)
#endif
#define DN_UNROLL _Pragma("clang loop unroll(full)")
// DN_UNSTEP 1 (Metal only): the loops of a step are unrolled too, which a tile of 64 tokens needs: with more than two
// accumulators along the tokens they are otherwise indexed by a variable and the product is 3.4 times slower (kksimp/ail#3001)
#ifndef DN_UNSTEP
#define DN_UNSTEP 0
#endif
#if DN_UNSTEP && !DN_SG
#define DN_UN DN_UNROLL
#else
#define DN_UN
#endif

// gelu(x) = x Phi(x) = max(x, 0) - |x| Phi(-|x|). Phi(-a) = exp(-a a / 2) t P(t) with t = 1 / (1 + 0.19 a) and P of degree 9,
// a relative minimax fit over 0 <= a <= 14 made for this file (relative error 6e-9 before rounding). In f32 the result is
// within 1e-7 max(1, |x|) of the exact one when `exp` is correctly rounded.
static inline float dn_gelu(float x) {
    float a = fabs(x);
    float t = 1.0f / (1.0f + 0.19f * a);
    float p = -8.815015852e-02f;
    p = p * t + 4.198145866e-01f;
    p = p * t + -6.891824603e-01f;
    p = p * t + 7.964210510e-01f;
    p = p * t + -4.683788717e-01f;
    p = p * t + 2.969620824e-01f;
    p = p * t + -4.734616727e-03f;
    p = p * t + 8.716190606e-02f;
    p = p * t + 7.420854270e-02f;
    p = p * t + 7.587796450e-02f;
    float q = p * t * exp(-0.5f * a * a);
    return (x > 0.0f ? x : 0.0f) - a * q;
}

// Four activations at `p`, of which `left` are in the row; zeros past them.
static inline float4 dn_x(device const float *p, int left) {
    float4 r = float4(0.0f);
    if (left >= 4) {
        r = *(device const packed_float4 *)p;
    } else {
        float z[4];
        for (int c = 0; c < 4; c++) {
            z[c] = 0.0f;
            if (c < left) z[c] = p[c];
        }
        r = float4(z[0], z[1], z[2], z[3]);
    }
    return r;
}

#if DN_F32
#define DN_W float
static inline float4 dn_w(device const float *p, int left) { return dn_x(p, left); }
#else
#define DN_W ushort
// Four weights at `p` (16-bit patterns, aligned to 2 bytes only), of which `left` are in the row, widened to f32.
static inline float4 dn_w(device const ushort *p, int left) {
    ushort4 h = ushort4(ushort(0));
    if (left >= 4) {
        h = *(device const packed_ushort4 *)p;
    } else {
        ushort z[4];
        for (int c = 0; c < 4; c++) {
            z[c] = ushort(0);
            if (c < left) z[c] = p[c];
        }
        h = ushort4(z[0], z[1], z[2], z[3]);
    }
#if DN_BF16
    return as_type<float4>(uint4(h) << 16u);
#else
    return float4(as_type<half4>(h));
#endif
}
#endif
