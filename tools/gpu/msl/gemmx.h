// The float batched product of prefill in MLX's shape (std.gpu.55, `gemm_mx`; Metal only): the product of `gemm_u4f` of
// gemmf.h (same buffers, constants, tile order `MF_ORDER` and results) for an MLX 4-bit matrix, with the threadgroup tiles and
// SIMD-group fragments of MLX's `affine_qmm_t`. Algorithm ported from MLX (https://github.com/ml-explore/mlx, MIT licence,
// Copyright © 2023-2024 Apple Inc.): `qmm_t_impl` and `QuantizedBlockLoader` of mlx/backend/metal/kernels/quantized.h, and
// `BlockMMA` / `BaseMMAFrag` of mlx/backend/metal/kernels/steel/gemm/mma.h. What is MLX's: the tile of `MX_BM` tokens by
// `MX_BN` rows by `MX_BK` columns with 2 x 2 SIMD groups, each holding `MX_BM / 16` x `MX_BN / 16` 8 x 8 accumulators
// interleaved with a stride of 16 (SIMD group s starts at token 8 (s / 2) and row 8 (s % 2)); tiles in threadgroup memory as
// half precision with rows padded by 8 halves (no bank conflicts for the fragment loads); fragments loaded element by element
// into each lane's two numbers (`thread_elements`, the lane's coordinates from `get_coord`) and converted to float, so the
// products are float x float; results stored from the accumulators straight to device memory (no threadgroup round trip).
// What differs: the activations are f32 in device memory (rounded to half in the tile unless `MX_XF`), the weights are
// dequantised in f32 with one rounding to half (as `gemm_u4f` with `MF_HALFW`), and with `MX_PF` the next step's loads are
// issued before this step's products.
//
// Knobs (each a define in front, std/gpu/quant.ail `GemmX`):
//   MX_BM 8, 16, 32 or 64 tokens (8 and 16 with MX_WM 1, for a prompt's short last pass; 8 with MX_BK 64), MX_BN 32, 64 or 128 rows, MX_BK 32 or 64 columns a step (the weights: 4, 8 or 16 bytes a thread)
//   MX_HMMA 1: half fragments (half x half summed in float) instead of float ones
//   MX_XF 1: the activations' tile in f32 (no rounding of the activations; not with MX_HMMA)
//   MX_SGL 1: fragments with `simdgroup_load` (B transposed) instead of element loads (with MX_HMMA and not MX_XF)
//   MX_DB 1: two sets of tiles, one barrier a step instead of two (the tiles must fit 32 KiB of threadgroup memory)
//   MX_PF 0: the step's loads after the barrier, as MLX (1, the default: issued before the previous step's products)
//   MX_XH 1: `x` is half precision in device memory (the micro-benchmark, and the down product after `MX_GLU` with `MX_OH`)
//   MX_WM 1, 2 or 4: SIMD groups along the tokens (4 / MX_WM along the rows); 2, MLX's 2 x 2. A SIMD group holds
//     MX_BM / (8 MX_WM) x MX_BN / (8 (4 / MX_WM)) accumulators: 32 128 32 with MX_WM 1 is 4 x 4 of them (8 fragment loads
//     for 16 products a step of 8 columns, against 6 for 8 at 32 64 32)
//   MX_GLU 1: the gated product's SwiGLU in the epilogue (std.gpu.36): the weights are `2 rows` rows, the gate in rows
//     0 .. rows and the up product in rows .. 2 rows; a tile holds MX_BN / 2 of each, so each lane holds both numbers of an
//     output, and `out[t * ostride + obase + r]` is `swiglu_tok_f32`'s g / (1 + exp32(-g)) * u (same operations, no fused
//     multiply-add), with g and u the sums plus their bias as `hasb`: no SwiGLU pass, half the output written
//   MX_OH 1 (with MX_GLU or MX_MOE): `out` is half precision (the next product's tile would round it to half anyway: same bits)
//   MX_RES 1: `out[i] = res[i] + (sum + bias)` (`Ops32.add` of the residual in the epilogue, same bits); `res` is buffer 6
//     and the constants move up by one
//   MX_FMT 0: MLX 4-bit (above). 8: GGUF Q8_0, rows of `cols / 32` blocks of 34 bytes (d, a half; 32 i8 weights), weight =
//     d * q, rounded once to half; buffers 1 and 2 and the constants `group` and `sfmt` are unused (kksimp/ail#2901)
//     2, 3, 4, 5, 6: GGUF Q2_K to Q6_K. 40, 41, 50, 51: Q4_0, Q4_1, Q5_0, Q5_1. 16, 17: F16 and BF16. The layouts and the weights are
//     gemmb.h's (Q4_K's and Q6_K's also gemmf.h's), rounded once to half; a thread makes 16 weights a step (MX_BN * MX_BK
//     2048), all of one scale. `cols` a multiple of the format's block.
//     With MX_GLU the GGUF formats read the gate's rows from buffer 0 and the up product's from buffer 1 (two matrices of
//     `rows` rows, as a GGUF file has them).
//     48: MXFP4, blocks of 17 bytes (the scale's power of two, then 32 4-bit floats); gemmb.h has the values.
//   MX_MOE 1: the experts of a mixture (std.gpu.62, expertss.h), of a GGUF format: the matrices hold every expert's rows, and a
//     tile's tokens are picks of one expert. Buffers: 0 the matrix, 1 with MX_GLU the up matrix, 2 the tiles (three numbers each:
//     the expert, its first place in the order, the picks), 3 x, 4 bias, 5 out, 6 the order of the picks, 7 the up matrix's
//     bias. Constants: 8 rows (an expert's), 9 cols, 10 the picks a row of `x` is read for (`used`, or 1 where each pick has
//     its own), 11 the activation of `ex_act` (experts.h), 12 hasb, 13 the rows from one expert to the next, 14 and 15 the
//     first row of the gate and of the up matrix in an expert's. Pick `k`'s results go to `out[k * rows + r]`. Tiles go by row
//     first (MF_ORDER 0). A tile of no picks ends at once.
//   MX_STORE 1 (with MX_SGL): the results go through threadgroup memory (`simdgroup_store`), for the SPIR-V translation
//     (std.gpu.61), which has no `thread_elements`
// The step's loops are unrolled in full: on the M2 at 64 64 32 hmma nopf the products of a Q8_0 layer take 18.5 ms instead of
// 19.6, and a pass of 64 tokens of a 4B MLX 4-bit model about 268 ms instead of 281, with the same outputs.
#include <metal_stdlib>
#include <metal_simdgroup_matrix>
using namespace metal;

#ifndef MX_BM
#define MX_BM 32
#endif
#ifndef MX_BN
#define MX_BN 32
#endif
#ifndef MX_BK
#define MX_BK 32
#endif
#ifndef MX_HMMA
#define MX_HMMA 0
#endif
#ifndef MX_XF
#define MX_XF 0
#endif
#ifndef MX_SGL
#define MX_SGL 0
#endif
// threads a threadgroup: 128 or 256 (4 or 8 SIMD groups)
#ifndef MX_NT
#define MX_NT 128
#endif
#ifndef MX_CB
#define MX_CB 0
#endif
#ifndef MX_DB
#define MX_DB 0
#endif
#ifndef MX_PF
#define MX_PF 1
#endif
#ifndef MX_XH
#define MX_XH 0
#endif
#ifndef MX_WM
#define MX_WM 2
#endif
#ifndef MX_GLU
#define MX_GLU 0
#endif
#ifndef MX_OH
#define MX_OH 0
#endif
#ifndef MX_RES
#define MX_RES 0
#endif
#ifndef MF_ORDER
#define MF_ORDER 0
#endif
#ifndef MX_FMT
#define MX_FMT 0
#endif
#ifndef MX_MOE
#define MX_MOE 0
#endif
#ifndef MX_STORE
#define MX_STORE 0
#endif
// `MX_G` 1: a GGUF format of 16 weights a thread a step; `MX_BLK` bytes a block of `MX_BLKN` weights
#if MX_FMT == 0 || MX_FMT == 8
#define MX_G 0
#else
#define MX_G 1
#if MX_BN * MX_BK != 16 * MX_NT && MX_BN * MX_BK != 32 * MX_NT
#error "a GGUF format takes 16 weights a thread a step"
#endif
#endif
#if MX_FMT == 2
#define MX_BLK 84
#define MX_BLKN 256
#elif MX_FMT == 3
#define MX_BLK 110
#define MX_BLKN 256
#elif MX_FMT == 4
#define MX_BLK 144
#define MX_BLKN 256
#elif MX_FMT == 5
#define MX_BLK 176
#define MX_BLKN 256
#elif MX_FMT == 6
#define MX_BLK 210
#define MX_BLKN 256
#elif MX_FMT == 8
#define MX_BLK 34
#define MX_BLKN 32
#elif MX_FMT == 16 || MX_FMT == 17
#define MX_BLK 64
#define MX_BLKN 32
#elif MX_FMT == 40
#define MX_BLK 18
#define MX_BLKN 32
#elif MX_FMT == 41
#define MX_BLK 20
#define MX_BLKN 32
#elif MX_FMT == 50
#define MX_BLK 22
#define MX_BLKN 32
#elif MX_FMT == 51
#define MX_BLK 24
#define MX_BLKN 32
#elif MX_FMT == 48
#define MX_BLK 17
#define MX_BLKN 32
#elif MX_FMT != 0
#error "MX_FMT is 0 (MLX 4-bit) or a GGUF format: 2 to 6, 8, 16, 17, 40, 41, 48, 50, 51"
#endif
#if MX_MOE && (MX_FMT == 0 || MX_RES || MF_ORDER != 0)
#error "MX_MOE takes a GGUF format, the plain or the gated epilogue, and tiles by row"
#endif
#define MX_WN (MX_NT / 32 / MX_WM)
#if MX_WM != 1 && MX_WM != 2 && MX_WM != 4
#error "MX_WM is 1, 2 or 4"
#endif
#if MX_BM % (8 * MX_WM) != 0 || MX_BN % (8 * MX_WN) != 0
#error "the tile holds whole fragments of every SIMD group"
#endif
#if MX_GLU && (MX_BN / (8 * MX_WN)) % 2 != 0
#error "MX_GLU needs an even number of fragments a SIMD group along the rows"
#endif
#if MX_OH && !MX_GLU && !MX_MOE
#error "MX_OH needs MX_GLU or MX_MOE"
#endif
#if MX_GLU && MX_RES
#error "MX_GLU and MX_RES are separate epilogues"
#endif
#if MX_HMMA && MX_XF
#error "MX_XF needs float fragments"
#endif
#if MX_CB && !MX_SGL
#error "MX_CB needs MX_SGL"
#endif
#if MX_SGL && (!MX_HMMA || MX_XF)
#error "MX_SGL needs half fragments and a half activations' tile"
#endif

// accumulators a SIMD group along the tokens and the rows (8 MX_WM and 8 MX_WN apart); padded rows of the tiles (8 halves)
#define MX_TM (MX_BM / (8 * MX_WM))
#define MX_TN (MX_BN / (8 * MX_WN))
// rows of the output a tile (half the tile's rows with MX_GLU)
#define MX_OR (MX_GLU ? MX_BN / 2 : MX_BN)
#if MX_CB
#define MX_LD MX_BK
// the number of row `r`, column `c` in a tile of whole 8 x 8 blocks, each lying together (row by row), a row of blocks at a time
#define MX_AT(r, c) ((((r) / 8) * (MX_BK / 8) + (c) / 8) * 64 + (r) % 8 * 8 + (c) % 8)
#else
#define MX_LD (MX_BK + 8)
#define MX_AT(r, c) ((r) * MX_LD + (c))
#endif
// the weights' four numbers of row `r` from column `c`; with MX_CB 2 each block lies column by column, so its load needs no transpose
#if MX_CB == 2
#define MX_PUTW(r, c, v)                                                                                                       \
    do {                                                                                                                       \
        half4 pv = (v);                                                                                                        \
        threadgroup half *pp = wb + (((r) / 8) * (MX_BK / 8) + (c) / 8) * 64 + (c) % 8 * 8 + (r) % 8;                          \
        pp[0] = pv.x;                                                                                                          \
        pp[8] = pv.y;                                                                                                          \
        pp[16] = pv.z;                                                                                                         \
        pp[24] = pv.w;                                                                                                         \
    } while (0)
#elif MX_STORE
#define MX_PUTW(r, c, v)                                                                                                       \
    do {                                                                                                                       \
        half4 pv = (v);                                                                                                        \
        int pi = MX_AT(r, c);                                                                                                  \
        wb[pi] = pv.x;                                                                                                         \
        wb[pi + 1] = pv.y;                                                                                                     \
        wb[pi + 2] = pv.z;                                                                                                     \
        wb[pi + 3] = pv.w;                                                                                                     \
    } while (0)
#else
#define MX_PUTW(r, c, v) *(threadgroup half4 *)(wb + MX_AT(r, c)) = (v)
#endif
// bytes of weights a thread dequantises a step (4, 8 or 16) and threads a row of the tile
#define MX_WB (MX_BN * MX_BK / 2 / MX_NT)
#define MX_TPR (MX_BK / 2 / MX_WB)
// four-number vectors of activations a thread loads a step
#define MX_NX (MX_BM * MX_BK / 4 / MX_NT)
#define MX_NB (MX_DB ? 2 : 1)
#if MX_XF
#define MX_XT float
#define MX_XT4 float4
#else
#define MX_XT half
#define MX_XT4 half4
#endif
// four activations at row `r`, column `c` of their tile
#if MX_STORE
#define MX_PUTX(r, c, v)                                                                                                       \
    do {                                                                                                                       \
        MX_XT4 pv = (v);                                                                                                       \
        int pi = MX_AT(r, c);                                                                                                  \
        xb[pi] = pv.x;                                                                                                         \
        xb[pi + 1] = pv.y;                                                                                                     \
        xb[pi + 2] = pv.z;                                                                                                     \
        xb[pi + 3] = pv.w;                                                                                                     \
    } while (0)
#else
#define MX_PUTX(r, c, v) *(threadgroup MX_XT4 *)(xb + MX_AT(r, c)) = (v)
#endif
#if MX_HMMA
#define MX_FM simdgroup_half8x8
#define MX_FE half
#define MX_FE2 half2
#else
#define MX_FM simdgroup_float8x8
#define MX_FE float
#define MX_FE2 float2
#endif
#if MX_XH
#define MX_XIN half
#define MX_XIN4 half4
#else
#define MX_XIN float
#define MX_XIN4 float4
#endif
#if MX_OH
#define MX_OT half
#else
#define MX_OT float
#endif
// a loop unrolled in full (MLX's STEEL_PRAGMA_UNROLL)
#define MX_UNROLL _Pragma("clang loop unroll(full)")
// the constants' buffer indices: after `res` with MX_RES
#if MX_RES
#define MX_K6 7
#define MX_K7 8
#define MX_K8 9
#define MX_K9 10
#define MX_K10 11
#define MX_K11 12
#define MX_K12 13
#define MX_K13 14
#else
#define MX_K6 6
#define MX_K7 7
#define MX_K8 8
#define MX_K9 9
#define MX_K10 10
#define MX_K11 11
#define MX_K12 12
#define MX_K13 13
#endif

#if MX_GLU
// `e32_exp` of ops32.h (Cephes' expf with explicit operations), so the SwiGLU is `swiglu_tok_f32`'s bits; no fused multiply-add
#pragma METAL fp contract(off)
static inline float mx_pow2(int k) { return as_type<float>(uint(k + 127) << 23); }
static inline float mx_exp(float x) {
    if (x != x) return x;
    if (x >= 88.0f) return as_type<float>(0x7F800000u);
    if (x < -87.0f) return 0.0f;
    float fx = floor(x * 1.44269504088896341f + 0.5f);
    float r = x - fx * 0.693359375f;
    r = r - fx * -2.12194440e-4f;
    float z = r * r;
    float y = 1.9875691500E-4f;
    y = y * r + 1.3981999507E-3f;
    y = y * r + 8.3334519073E-3f;
    y = y * r + 4.1665795894E-2f;
    y = y * r + 1.6666665459E-1f;
    y = y * r + 5.0000001201E-1f;
    y = y * z + r + 1.0f;
    return y * mx_pow2(int(fx));
}
#endif

static inline float mx_scale(ushort h, int sfmt) {
    return sfmt == 1 ? as_type<float>(uint(h) << 16) : float(as_type<half>(h));
}

// The loads of the step at column `k0` into registers: this thread's activations (`u`) and weights (`wv`, with the
// scale `s` and bias `b` of their group; zeros for a row past `rows`). Q8_0: the thread's `2 * MX_WB` weights from column
// `k0 + 2 * lb` (inside one block: that count is 8, 16 or 32 and its start a multiple of it) and their block's scale `s`.
#if MX_G
// What a thread keeps of its 16 weights between the load and the store: `wv` their bytes (nibbles or 2-bit parts, `sh` the
// shift), `wh` the bytes with their upper bits (`hs` the shift; Q5_0 and Q5_1: `hs` the 16 bits), and scale `s` and minimum `b`.
#define MX_WV 4
// runs of 16 weights a thread unpacks a step
#define MX_CH (MX_WB / 8)
#define MX_HALF(p) float(*(device const half *)(p))
#define MX_B16(v, p)                                                                                                           \
    do {                                                                                                                       \
        for (int k = 0; k < 4; k++) v[k] = uchar4(*(device const packed_uchar4 *)((p) + 4 * k));                               \
    } while (0)
#if MX_FMT == 4 || MX_FMT == 5
// Q4_K's and Q5_K's 16 bytes of scales are read once a block and kept in `hd`
#define MX_GLOAD                                                                                                               \
    if (i < MX_BK) hd = *(device const uint4 *)blk;                                                                            \
    uint z = uint(j & 3) * 8u;                                                                                                 \
    uint sj = j < 4 ? (hd.y >> z) & 63u : ((hd.w >> z) & 15u) | (((hd.y >> (z + 6u)) & 3u) << 4);                              \
    uint mj = j < 4 ? (hd.z >> z) & 63u : ((hd.w >> (z + 4u)) & 15u) | (((hd.z >> (z + 6u)) & 3u) << 4);                       \
    s = float(as_type<half>(ushort(hd.x & 0xFFFFu))) * float(sj);                                                              \
    b = -(float(as_type<half>(ushort(hd.x >> 16))) * float(mj));                                                               \
    sh = 4 * (j & 1);                                                                                                          \
    MX_B16(wv, blk + (MX_FMT == 4 ? 16 : 48) + 32 * (j / 2) + 16 * hh);                                                        \
    if (MX_FMT == 5) {                                                                                                         \
        hs = j;                                                                                                                \
        MX_B16(wh, blk + 16 + 16 * hh);                                                                                        \
    }
#elif MX_FMT == 6
#define MX_GLOAD                                                                                                               \
    s = MX_HALF(blk + 208) * float(*(device const char *)(blk + 192 + 2 * j + hh));                                            \
    sh = 4 * (j % 4 / 2);                                                                                                      \
    hs = 2 * (j % 4);                                                                                                          \
    MX_B16(wv, blk + 64 * (j / 4) + 32 * (j % 2) + 16 * hh);                                                                   \
    MX_B16(wh, blk + 128 + 32 * (j / 4) + 16 * hh);
#elif MX_FMT == 3
#define MX_GLOAD                                                                                                               \
    int l = 2 * j + hh;                                                                                                        \
    int sl = (int(blk[96 + l % 8]) >> (l < 8 ? 0 : 4)) & 15;                                                                   \
    s = MX_HALF(blk + 108) * float((sl | (((int(blk[104 + l % 4]) >> (2 * (l / 4))) & 3) << 4)) - 32);                         \
    sh = 2 * (j % 4);                                                                                                          \
    hs = j;                                                                                                                    \
    MX_B16(wv, blk + 32 + 32 * (j / 4) + 16 * hh);                                                                             \
    MX_B16(wh, blk + 16 * hh);
#elif MX_FMT == 2
#define MX_GLOAD                                                                                                               \
    int sm = int(blk[2 * j + hh]);                                                                                             \
    s = MX_HALF(blk + 80) * float(sm & 15);                                                                                    \
    b = -(MX_HALF(blk + 82) * float(sm >> 4));                                                                                 \
    sh = 2 * (j % 4);                                                                                                          \
    MX_B16(wv, blk + 16 + 32 * (j / 4) + 16 * hh);
#elif MX_FMT == 16 || MX_FMT == 17
#define MX_GLOAD                                                                                                               \
    MX_B16(wv, blk + 32 * hh);                                                                                                 \
    MX_B16(wh, blk + 32 * hh + 16);
#elif MX_FMT == 40 || MX_FMT == 41
#define MX_GLOAD                                                                                                               \
    s = MX_HALF(blk);                                                                                                          \
    if (MX_FMT == 41) b = MX_HALF(blk + 2);                                                                                    \
    sh = 4 * hh;                                                                                                               \
    MX_B16(wv, blk + MX_BLK - 16);
#elif MX_FMT == 48
#define MX_GLOAD                                                                                                               \
    uint ex = uint(blk[0]);                                                                                                    \
    s = as_type<float>(ex < 2u ? 0x00200000u << ex : (ex - 1u) << 23);                                                         \
    sh = 4 * hh;                                                                                                               \
    MX_B16(wv, blk + 1);
#else
#define MX_GLOAD                                                                                                               \
    s = MX_HALF(blk);                                                                                                          \
    if (MX_FMT == 51) b = MX_HALF(blk + 2);                                                                                    \
    sh = 4 * hh;                                                                                                               \
    hs = int(*(device const ushort *)(blk + MX_BLK - 20 + 2 * hh));                                                            \
    MX_B16(wv, blk + MX_BLK - 16);
#endif
#define MX_WEIGHTS(k0)                                                                                                         \
    do {                                                                                                                       \
        for (int q = 0; q < MX_CH; q++) {                                                                                      \
            int c = (k0) + 2 * lb + 16 * q, i = c % MX_BLKN, j = i / 32, hh = i % 32 / 16;                                     \
            device const uchar *blk = wp + c / MX_BLKN * MX_BLK;                                                               \
            thread uchar4 *wv = wvs[q], *wh = whs[q];                                                                          \
            thread float &s = ss[q], &b = bs[q];                                                                               \
            thread int &sh = shs[q], &hs = hss[q];                                                                             \
            (void)j, (void)wh, (void)b, (void)sh, (void)hs;                                                                    \
            MX_GLOAD                                                                                                           \
        }                                                                                                                      \
    } while (0)
#if MX_FMT == 16 || MX_FMT == 17
// four numbers from 8 bytes
static inline half4 mx_half(uchar4 lo, uchar4 hi) {
    ushort2 a = as_type<ushort2>(lo), z = as_type<ushort2>(hi);
#if MX_FMT == 16
    return half4(as_type<half>(a.x), as_type<half>(a.y), as_type<half>(z.x), as_type<half>(z.y));
#else
    return half4(float4(as_type<float>(uint(a.x) << 16), as_type<float>(uint(a.y) << 16), as_type<float>(uint(z.x) << 16),
                        as_type<float>(uint(z.y) << 16)));
#endif
}
#endif
// weights 4 k .. 4 k + 3 of the thread's 16, before the scale and the minimum
static inline float4 mx_val(uchar4 v, uchar4 h, int sh, int hs, int k) {
#if MX_FMT == 4 || MX_FMT == 41
    return float4((v >> uchar4(sh)) & uchar4(15));
#elif MX_FMT == 48
    // a sign and one of 0, 1, 2, 3, 4, 6, 8, 12
    uchar4 n = (v >> uchar4(sh)) & uchar4(15);
    float4 m = float4(n & uchar4(7));
    return (m + max(m - 4.0f, 0.0f) + 2.0f * max(m - 6.0f, 0.0f)) * (1.0f - 2.0f * float4(n >> uchar4(3)));
#elif MX_FMT == 40
    return float4((v >> uchar4(sh)) & uchar4(15)) - 8.0f;
#elif MX_FMT == 2
    return float4((v >> uchar4(sh)) & uchar4(3));
#elif MX_FMT == 5
    return float4((v >> uchar4(sh)) & uchar4(15)) + 16.0f * float4((h >> uchar4(hs)) & uchar4(1));
#elif MX_FMT == 6
    return float4((v >> uchar4(sh)) & uchar4(15)) + 16.0f * float4((h >> uchar4(hs)) & uchar4(3)) - 32.0f;
#elif MX_FMT == 3
    return float4((v >> uchar4(sh)) & uchar4(3)) + 4.0f * float4((h >> uchar4(hs)) & uchar4(1)) - 4.0f;
#else
    float4 top = float4((hs >> (4 * k)) & 1, (hs >> (4 * k + 1)) & 1, (hs >> (4 * k + 2)) & 1, (hs >> (4 * k + 3)) & 1);
    float4 q = float4((v >> uchar4(sh)) & uchar4(15)) + 16.0f * top;
    return MX_FMT == 50 ? q - 16.0f : q;
#endif
}
#elif MX_FMT == 8
#define MX_WV (MX_WB / 2)
#define MX_WEIGHTS(k0)                                                                                                         \
    do {                                                                                                                       \
        int c = (k0) + 2 * lb;                                                                                                 \
        device const uchar *blk = wp + (c / 32) * 34;                                                                          \
        for (int k = 0; k < MX_WV; k++) wv[k] = *(device const packed_char4 *)(blk + 2 + c % 32 + 4 * k);                      \
        s = row_in ? float(*(device const half *)blk) : 0.0f;                                                                  \
    } while (0)
#else
#define MX_WV (MX_WB / 4)
#define MX_WEIGHTS(k0)                                                                                                         \
    do {                                                                                                                       \
        for (int k = 0; k < MX_WV; k++) wv[k] = ((device const uint *)(wp + (k0) / 2))[k];                                     \
        int g = ((k0) + 2 * lb) / group;                                                                                       \
        s = row_in ? mx_scale(scp[g], sfmt) : 0.0f;                                                                            \
        b = row_in ? mx_scale(bip[g], sfmt) : 0.0f;                                                                            \
    } while (0)
#endif
// the row of `x` of this thread's activations `q` (token `t` of the tile)
#if MX_MOE
#define MX_XROW(q, t) ulong(xr[q])
#else
#define MX_XROW(q, t) ulong(t)
#endif
#define MX_LOAD(k0)                                                                                                                   \
    do {                                                                                                                              \
        for (int q = 0; q < MX_NX; q++) {                                                                                             \
            int e = int(tid) + MX_NT * q;                                                                                               \
            int t = t0 + e / (MX_BK / 4);                                                                                             \
            u[q] = t < ntok ? float4(*(device const MX_XIN4 *)(x + MX_XROW(q, t) * ulong(cols) + ulong((k0) + e % (MX_BK / 4) * 4)))  \
                            : float4(0.0f);                                                                                           \
        }                                                                                                                             \
        MX_WEIGHTS(k0);                                                                                                               \
    } while (0)

// the biases of the output's row `r`, and the gated activation
#if MX_MOE
#define MX_BG(r) bias[wrow + (r)]
#define MX_BU(r) bu[urow + (r)]
#define MX_ACT(g, u) ex_act(act, g, u)
#elif MX_GLU
#define MX_BG(r) bias[r]
#define MX_BU(r) bias[rows + (r)]
#define MX_ACT(g, u) (g / (1.0f + mx_exp(-g)) * u)
#else
#define MX_BG(r) bias[obase + (r)]
#endif

// Buffers: 0 weights, 1 scales, 2 biases, 3 x, 4 bias, 5 out (6 res with MX_RES). Constants: 6 rows, 7 cols, 8 ntok, 9 group,
// 10 sfmt, 11 hasb, 12 ostride, 13 obase (as `gemm_u4f`; one later with MX_RES). `cols` a multiple of `MX_BK`, `group` a
// multiple of 32. With MX_GLU `rows` is the output's rows (the weights have twice as many).
kernel void gemm_mx(
    device const uchar *w [[buffer(0)]],
#if MX_MOE
    device const uchar *wu [[buffer(1)]],
    device const int *tl [[buffer(2)]],
    device const MX_XIN *x [[buffer(3)]],
    device const float *bias [[buffer(4)]],
    device MX_OT *out [[buffer(5)]],
    device const int *ord [[buffer(6)]],
    device const float *bu [[buffer(7)]],
    constant int &rows [[buffer(8)]],
    constant int &cols [[buffer(9)]],
    constant int &per [[buffer(10)]],
    constant int &act [[buffer(11)]],
    constant int &hasb [[buffer(12)]],
    constant int &stride [[buffer(13)]],
    constant int &goff [[buffer(14)]],
    constant int &uoff [[buffer(15)]],
#else
    device const ushort *sc [[buffer(1)]],
    device const ushort *bi [[buffer(2)]],
    device const MX_XIN *x [[buffer(3)]],
    device const float *bias [[buffer(4)]],
    device MX_OT *out [[buffer(5)]],
#if MX_RES
    device const float *res [[buffer(6)]],
#endif
    constant int &rows [[buffer(MX_K6)]],
    constant int &cols [[buffer(MX_K7)]],
    constant int &ntok [[buffer(MX_K8)]],
    constant int &group [[buffer(MX_K9)]],
    constant int &sfmt [[buffer(MX_K10)]],
    constant int &hasb [[buffer(MX_K11)]],
    constant int &ostride [[buffer(MX_K12)]],
    constant int &obase [[buffer(MX_K13)]],
#endif
    uint tg [[threadgroup_position_in_grid]],
    uint tid [[thread_index_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    int nrt = (rows + MX_OR - 1) / MX_OR;
#if MX_MOE
    device const int *tile = tl + 3 * (int(tg) / nrt);
    int ntok = tile[2], first = tile[1];
    if (ntok == 0) return;
    int r0 = (int(tg) % nrt) * MX_OR, t0 = 0;
    // the expert's first rows
    int wrow = tile[0] * stride + goff;
    int xr[MX_NX];
    for (int q = 0; q < MX_NX; q++) {
        int t = (int(tid) + MX_NT * q) / (MX_BK / 4);
        xr[q] = t < ntok ? ord[first + t] / per : 0;
    }
#if MX_GLU
    int urow = tile[0] * stride + uoff;
#endif
#endif
    threadgroup MX_XT xs[MX_NB * MX_BM * MX_LD];
    threadgroup half ws[MX_NB * MX_BN * MX_LD];
#if MX_STORE
    threadgroup float es[MX_BM * MX_BN];
#endif
#if MX_MOE
#elif MF_ORDER == 0
    int r0 = (int(tg) % nrt) * MX_OR;
    int t0 = (int(tg) / nrt) * MX_BM;
#else
    int ntt = (ntok + MX_BM - 1) / MX_BM;
    int pan = int(tg) / (MF_ORDER * ntt);
    int left = nrt - pan * MF_ORDER;
    int pw = left < MF_ORDER ? left : MF_ORDER;
    int inp = int(tg) - pan * MF_ORDER * ntt;
    int r0 = (pan * MF_ORDER + inp % pw) * MX_OR;
    int t0 = (inp / pw) * MX_BM;
#endif
#if MX_FMT == 0
    int groups = cols / group;
#endif
    // the weights this thread dequantises: bytes `lb ..` +`MX_WB` of the step in row `lr` of the tile
    int lr = int(tid) / MX_TPR;
    int lb = (int(tid) % MX_TPR) * MX_WB;
#if MX_GLU
    // the tile's rows 0 .. MX_BN / 2 are gate rows r0 .., the rest the up rows: rows + r0 .., or r0 .. of buffer 1 (GGUF)
    int lo = lr % (MX_BN / 2);
    bool row_in = r0 + lo < rows;
#if MX_FMT == 0
    int row = (row_in ? r0 + lo : rows - 1) + (lr / (MX_BN / 2)) * rows;
#else
    int row = row_in ? r0 + lo : rows - 1;
#if MX_MOE
    if (lr >= MX_BN / 2) {
        w = wu;
        row += urow - wrow;
    }
#else
    if (lr >= MX_BN / 2) w = (device const uchar *)sc;
#endif
#endif
#else
    bool row_in = r0 + lr < rows;
    int row = row_in ? r0 + lr : rows - 1;
#endif
#if MX_MOE
    row += wrow;
#endif
#if MX_FMT != 0
    device const uchar *wp = w + ulong(row) * ulong(cols / MX_BLKN * MX_BLK);
#else
    device const uchar *wp = w + ulong(row) * ulong(cols / 2) + ulong(lb);
    device const ushort *scp = sc + ulong(row) * ulong(groups);
    device const ushort *bip = bi + ulong(row) * ulong(groups);
#endif
    // this lane's two numbers of an 8 x 8 fragment: row `fm`, columns `fn` and `fn + 1` (MLX `BaseMMAFrag::get_coord`)
    int qid = int(lane) / 4;
    int fm = (qid & 4) + (int(lane) / 2) % 4;
    int fn = (qid & 2) * 2 + (int(lane) % 2) * 2;
    // the SIMD group's first token and row in the tile; its fragments are 8 MX_WM and 8 MX_WN apart
    int tm = 8 * (int(sg) / MX_WN);
    int tn = 8 * (int(sg) % MX_WN);
    simdgroup_float8x8 acc[MX_TM][MX_TN];
    for (int i = 0; i < MX_TM; i++)
        for (int j = 0; j < MX_TN; j++) acc[i][j] = simdgroup_float8x8(0.0f);
    float4 u[MX_NX];
#if MX_G
    uchar4 wvs[MX_CH][4], whs[MX_CH][4];
    uint4 hd = uint4(0u);
    float ss[MX_CH], bs[MX_CH];
    int shs[MX_CH], hss[MX_CH];
    for (int q = 0; q < MX_CH; q++) {
        ss[q] = bs[q] = 0.0f;
        shs[q] = hss[q] = 0;
        for (int k = 0; k < 4; k++) whs[q][k] = uchar4(0);
    }
    (void)hd;
#elif MX_FMT == 8
    char4 wv[MX_WV];
    float s = 0.0f;
#else
    uint wv[MX_WV];
    float s = 0.0f, b = 0.0f;
#endif
#if MX_PF
    MX_LOAD(0);
#endif
    int buf = 0;
    for (int k0 = 0; k0 < cols; k0 += MX_BK) {
#if !MX_PF
        MX_LOAD(k0);
#endif
#if !MX_DB
        threadgroup_barrier(mem_flags::mem_threadgroup);
#endif
        threadgroup MX_XT *xb = xs + buf * (MX_BM * MX_LD);
        threadgroup half *wb = ws + buf * (MX_BN * MX_LD);
        MX_UNROLL
        for (int q = 0; q < MX_NX; q++) {
            int e = int(tid) + MX_NT * q;
            MX_PUTX(e / (MX_BK / 4), e % (MX_BK / 4) * 4, MX_XT4(u[q]));
        }
        int lc = 2 * lb;
#if MX_FMT == 16 || MX_FMT == 17
        MX_UNROLL
        for (int q = 0; q < MX_CH; q++) {
            MX_PUTW(lr, lc + 16 * q, row_in ? mx_half(wvs[q][0], wvs[q][1]) : half4(half(0.0f)));
            MX_PUTW(lr, lc + 16 * q + 4, row_in ? mx_half(wvs[q][2], wvs[q][3]) : half4(half(0.0f)));
            MX_PUTW(lr, lc + 16 * q + 8, row_in ? mx_half(whs[q][0], whs[q][1]) : half4(half(0.0f)));
            MX_PUTW(lr, lc + 16 * q + 12, row_in ? mx_half(whs[q][2], whs[q][3]) : half4(half(0.0f)));
        }
#elif MX_G
        MX_UNROLL
        for (int q = 0; q < MX_CH; q++) {
            MX_UNROLL
            for (int k = 0; k < 4; k++)
                MX_PUTW(lr, lc + 16 * q + 4 * k,
                        row_in ? half4(fma(float4(ss[q]), mx_val(wvs[q][k], whs[q][k], shs[q], hss[q], k), float4(bs[q]))) : half4(half(0.0f)));
        }
#elif MX_FMT == 8
        MX_UNROLL
        for (int k = 0; k < MX_WV; k++) MX_PUTW(lr, lc + 4 * k, half4(float4(wv[k]) * s));
#else
        // byte j holds column 2j in its low nibble and 2j + 1 in its high one: four bytes are eight columns in order
        for (int k = 0; k < MX_WV; k++) {
            uchar4 by = as_type<uchar4>(wv[k]);
            float4 lo = float4(by & uchar4(15));
            float4 hi = float4(by >> uchar4(4));
            MX_PUTW(lr, lc + 8 * k, half4(fma(float4(s), float4(lo.x, hi.x, lo.y, hi.y), float4(b))));
            MX_PUTW(lr, lc + 8 * k + 4, half4(fma(float4(s), float4(lo.z, hi.z, lo.w, hi.w), float4(b))));
        }
#endif
        threadgroup_barrier(mem_flags::mem_threadgroup);
#if MX_PF
        if (k0 + MX_BK < cols) MX_LOAD(k0 + MX_BK);
#endif
        MX_UNROLL
        for (int kk = 0; kk < MX_BK; kk += 8) {
            MX_FM a[MX_TM];
            MX_FM bm[MX_TN];
            simdgroup_barrier(mem_flags::mem_none);
            MX_UNROLL
            for (int i = 0; i < MX_TM; i++) {
#if MX_CB
                simdgroup_load(a[i], xb + MX_AT(tm + 8 * MX_WM * i, kk), 8);
#elif MX_SGL
                simdgroup_load(a[i], xb + (tm + 8 * MX_WM * i) * MX_LD + kk, MX_LD);
#else
                threadgroup const MX_XT *ap = xb + (tm + 8 * MX_WM * i + fm) * MX_LD + kk + fn;
                reinterpret_cast<thread MX_FE2 &>(a[i].thread_elements()) = MX_FE2(MX_FE(ap[0]), MX_FE(ap[1]));
#endif
            }
            simdgroup_barrier(mem_flags::mem_none);
            MX_UNROLL
            for (int j = 0; j < MX_TN; j++) {
#if MX_CB == 2
                simdgroup_load(bm[j], wb + MX_AT(tn + 8 * MX_WN * j, kk), 8);
#elif MX_CB
                simdgroup_load(bm[j], wb + MX_AT(tn + 8 * MX_WN * j, kk), 8, ulong2(0, 0), true);
#elif MX_SGL
                simdgroup_load(bm[j], wb + (tn + 8 * MX_WN * j) * MX_LD + kk, MX_LD, ulong2(0, 0), true);
#else
                // B's element (k fm, n fn + e) is the weight of the tile's row tn + 8 MX_WN j + fn + e at column kk + fm
                threadgroup const half *bp = wb + (tn + 8 * MX_WN * j + fn) * MX_LD + kk + fm;
                reinterpret_cast<thread MX_FE2 &>(bm[j].thread_elements()) = MX_FE2(MX_FE(bp[0]), MX_FE(bp[MX_LD]));
#endif
            }
            simdgroup_barrier(mem_flags::mem_none);
            MX_UNROLL
            for (int i = 0; i < MX_TM; i++)
                MX_UNROLL for (int j = 0; j < MX_TN; j++) simdgroup_multiply_accumulate(acc[i][j], a[i], bm[j], acc[i][j]);
        }
#if MX_DB
        buf = 1 - buf;
#endif
    }
    // the results from the accumulators: token t0 + tm + 8 MX_WM i + fm, rows r0 + tn + 8 MX_WN j + fn and the next. The loops
    // are unrolled in full (as MLX's STEEL_PRAGMA_UNROLL), so `acc` is never indexed by a variable: a loop left rolled would put
    // the accumulators in memory for the whole kernel (the suspected cause of gate_up at 32 64 32 taking twice as long with
    // the SwiGLU epilogue on the M2, whose larger body the compiler may not unroll by itself).
#if MX_STORE
    // fragment (i, j) of this SIMD group
#define MX_EA(i, j) (((int(sg) * MX_TM + (i)) * MX_TN + (j)) * 64)
#define MX_EL(i, j) float2(es[MX_EA(i, j) + 8 * fm + fn], es[MX_EA(i, j) + 8 * fm + fn + 1])
    for (int i = 0; i < MX_TM; i++)
        for (int j = 0; j < MX_TN; j++) simdgroup_store(acc[i][j], es + MX_EA(i, j), 8);
    simdgroup_barrier(mem_flags::mem_threadgroup);
#else
#define MX_EL(i, j) reinterpret_cast<thread float2 &>(acc[i][j].thread_elements())
#endif
#if MX_GLU
    // first the gate and up sums of this lane, out of the fragments (a small body); then the SwiGLU and the stores
    float2 gs[MX_TM][MX_TN / 2], us[MX_TM][MX_TN / 2];
    MX_UNROLL
    for (int i = 0; i < MX_TM; i++) {
        MX_UNROLL
        for (int j = 0; j < MX_TN / 2; j++) {
            gs[i][j] = MX_EL(i, j);
            us[i][j] = MX_EL(i, j + MX_TN / 2);
        }
    }
#endif
    MX_UNROLL
    for (int i = 0; i < MX_TM; i++) {
        int t = t0 + tm + 8 * MX_WM * i + fm;
        if (t >= ntok) continue;
#if MX_MOE
        device MX_OT *op = out + ulong(ord[first + t]) * ulong(rows);
#else
        device MX_OT *op = out + ulong(t) * ulong(ostride) + ulong(obase);
#endif
#if MX_RES
        device const float *rp = res + ulong(t) * ulong(ostride) + ulong(obase);
#endif
#if MX_GLU
        // fragment j (gate rows) and j + MX_TN / 2 (the same rows of the up product, MX_BN / 2 further) are in this lane
        MX_UNROLL
        for (int j = 0; j < MX_TN / 2; j++) {
            int r = r0 + tn + 8 * MX_WN * j + fn;
            float2 g = gs[i][j], u = us[i][j];
            if (r < rows) {
                float gi = g.x + (hasb != 0 ? MX_BG(r) : 0.0f);
                float ui = u.x + (hasb != 0 ? MX_BU(r) : 0.0f);
                op[r] = MX_OT(MX_ACT(gi, ui));
            }
            if (r + 1 < rows) {
                float gi = g.y + (hasb != 0 ? MX_BG(r + 1) : 0.0f);
                float ui = u.y + (hasb != 0 ? MX_BU(r + 1) : 0.0f);
                op[r + 1] = MX_OT(MX_ACT(gi, ui));
            }
        }
#else
        MX_UNROLL
        for (int j = 0; j < MX_TN; j++) {
            int r = r0 + tn + 8 * MX_WN * j + fn;
            float2 v = MX_EL(i, j);
#if MX_RES
            if (r < rows) op[r] = rp[r] + (v.x + (hasb != 0 ? bias[obase + r] : 0.0f));
            if (r + 1 < rows) op[r + 1] = rp[r + 1] + (v.y + (hasb != 0 ? bias[obase + r + 1] : 0.0f));
#else
            if (r < rows) op[r] = MX_OT(v.x + (hasb != 0 ? MX_BG(r) : 0.0f));
            if (r + 1 < rows) op[r + 1] = MX_OT(v.y + (hasb != 0 ? MX_BG(r + 1) : 0.0f));
#endif
        }
#endif
    }
}
