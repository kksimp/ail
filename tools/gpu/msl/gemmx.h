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
//   MX_OH 1 (with MX_GLU): `out` is half precision (the next product's tile would round it to half anyway: same bits)
//   MX_RES 1: `out[i] = res[i] + (sum + bias)` (`Ops32.add` of the residual in the epilogue, same bits); `res` is buffer 6
//     and the constants move up by one
//   MX_FMT 0: MLX 4-bit (above). 8: GGUF Q8_0, rows of `cols / 32` blocks of 34 bytes (d, a half; 32 i8 weights), weight =
//     d * q, rounded once to half; buffers 1 and 2 and the constants `group` and `sfmt` are unused (kksimp/ail#2901)
//     6: GGUF Q6_K, rows of `cols / 256` blocks of 210 bytes (gemmf.h has the layout), weight = d * sc * (q - 32), rounded
//     once to half; a thread unpacks 8 or 16 weights a step, four at a time from two words, under one scale (so
//     MX_BN * MX_BK is at most 2048); buffers 1 and 2, `group` and `sfmt` unused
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
#if MX_FMT != 0 && MX_FMT != 6 && MX_FMT != 8
#error "MX_FMT is 0 (MLX 4-bit), 6 (Q6_K) or 8 (Q8_0)"
#endif
#if MX_FMT == 6 && MX_BN * MX_BK > 2048
#error "Q6_K: a thread's weights of a step lie under one scale (16 weights)"
#endif
#define MX_WN (4 / MX_WM)
#if MX_WM != 1 && MX_WM != 2 && MX_WM != 4
#error "MX_WM is 1, 2 or 4"
#endif
#if MX_BM % (8 * MX_WM) != 0 || MX_BN % (8 * MX_WN) != 0
#error "the tile holds whole fragments of every SIMD group"
#endif
#if MX_GLU && (MX_BN / (8 * MX_WN)) % 2 != 0
#error "MX_GLU needs an even number of fragments a SIMD group along the rows"
#endif
#if MX_OH && !MX_GLU
#error "MX_OH needs MX_GLU"
#endif
#if MX_GLU && MX_RES
#error "MX_GLU and MX_RES are separate epilogues"
#endif
#if MX_HMMA && MX_XF
#error "MX_XF needs float fragments"
#endif
#if MX_SGL && (!MX_HMMA || MX_XF)
#error "MX_SGL needs half fragments and a half activations' tile"
#endif

// accumulators a SIMD group along the tokens and the rows (8 MX_WM and 8 MX_WN apart); padded rows of the tiles (8 halves)
#define MX_TM (MX_BM / (8 * MX_WM))
#define MX_TN (MX_BN / (8 * MX_WN))
// rows of the output a tile (half the tile's rows with MX_GLU)
#define MX_OR (MX_GLU ? MX_BN / 2 : MX_BN)
#define MX_LD (MX_BK + 8)
// bytes of weights a thread dequantises a step (4, 8 or 16) and threads a row of the tile
#define MX_WB (MX_BN * MX_BK / 2 / 128)
#define MX_TPR (MX_BK / 2 / MX_WB)
// four-number vectors of activations a thread loads a step
#define MX_NX (MX_BM * MX_BK / 4 / 128)
#define MX_NB (MX_DB ? 2 : 1)
#if MX_XF
#define MX_XT float
#define MX_XT4 float4
#else
#define MX_XT half
#define MX_XT4 half4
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
#if MX_FMT == 8
#define MX_WV (MX_WB / 2)
#define MX_WEIGHTS(k0)                                                                                                         \
    do {                                                                                                                       \
        int c = (k0) + 2 * lb;                                                                                                 \
        device const uchar *blk = wp + (c / 32) * 34;                                                                          \
        for (int k = 0; k < MX_WV; k++) wv[k] = *(device const packed_char4 *)(blk + 2 + c % 32 + 4 * k);                      \
        s = row_in ? float(*(device const half *)blk) : 0.0f;                                                                  \
    } while (0)
#elif MX_FMT == 6
// Four weights' low bits lie in one word of `ql` and their two high bits in one of `qh`, both at multiples of 2 bytes. `kq` is
// the quarter of the half block, which says where in the bytes the bits are.
#define MX_WV (MX_WB / 2)
#define MX_WORD(p) as_type<uint>(ushort2(*(device const packed_ushort2 *)(p)))
#define MX_WEIGHTS(k0)                                                                                                         \
    do {                                                                                                                       \
        int c = (k0) + 2 * lb;                                                                                                 \
        device const uchar *blk = wp + (c / 256) * 210;                                                                        \
        int n = c % 256 / 128;                                                                                                 \
        kq = c % 128 / 32;                                                                                                     \
        for (int k = 0; k < MX_WV; k++) {                                                                                      \
            wv[k] = MX_WORD(blk + 64 * n + 32 * (kq % 2) + c % 32 + 4 * k);                                                    \
            wh[k] = MX_WORD(blk + 128 + 32 * n + c % 32 + 4 * k);                                                              \
        }                                                                                                                      \
        s = row_in ? float(*(device const half *)(blk + 208)) * float(as_type<char>(blk[192 + 8 * n + c % 32 / 16 + 2 * kq])) : 0.0f; \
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
#define MX_LOAD(k0)                                                                                                            \
    do {                                                                                                                       \
        for (int q = 0; q < MX_NX; q++) {                                                                                      \
            int e = int(tid) + 128 * q;                                                                                        \
            int t = t0 + e / (MX_BK / 4);                                                                                      \
            u[q] = t < ntok ? float4(*(device const MX_XIN4 *)(x + ulong(t) * ulong(cols) + ulong((k0) + e % (MX_BK / 4) * 4))) \
                            : float4(0.0f);                                                                                    \
        }                                                                                                                      \
        MX_WEIGHTS(k0);                                                                                                        \
    } while (0)

// Buffers: 0 weights, 1 scales, 2 biases, 3 x, 4 bias, 5 out (6 res with MX_RES). Constants: 6 rows, 7 cols, 8 ntok, 9 group,
// 10 sfmt, 11 hasb, 12 ostride, 13 obase (as `gemm_u4f`; one later with MX_RES). `cols` a multiple of `MX_BK`, `group` a
// multiple of 32. With MX_GLU `rows` is the output's rows (the weights have twice as many).
kernel void gemm_mx(
    device const uchar *w [[buffer(0)]],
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
    uint tg [[threadgroup_position_in_grid]],
    uint tid [[thread_index_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    threadgroup MX_XT xs[MX_NB * MX_BM * MX_LD];
    threadgroup half ws[MX_NB * MX_BN * MX_LD];
    int nrt = (rows + MX_OR - 1) / MX_OR;
#if MF_ORDER == 0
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
    int groups = cols / group;
    // the weights this thread dequantises: bytes `lb ..` +`MX_WB` of the step in row `lr` of the tile
    int lr = int(tid) / MX_TPR;
    int lb = (int(tid) % MX_TPR) * MX_WB;
#if MX_GLU
    // the tile's rows 0 .. MX_BN / 2 are gate rows r0 .., the rest the up rows rows + r0 ..
    int lo = lr % (MX_BN / 2);
    bool row_in = r0 + lo < rows;
    int row = (row_in ? r0 + lo : rows - 1) + (lr / (MX_BN / 2)) * rows;
#else
    bool row_in = r0 + lr < rows;
    int row = row_in ? r0 + lr : rows - 1;
#endif
#if MX_FMT == 8
    device const uchar *wp = w + ulong(row) * ulong(cols / 32 * 34);
#elif MX_FMT == 6
    device const uchar *wp = w + ulong(row) * ulong(cols / 256 * 210);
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
#if MX_FMT == 8
    char4 wv[MX_WV];
    float s = 0.0f;
#elif MX_FMT == 6
    uint wv[MX_WV], wh[MX_WV];
    int kq = 0;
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
            int e = int(tid) + 128 * q;
            *(threadgroup MX_XT4 *)(xb + e / (MX_BK / 4) * MX_LD + e % (MX_BK / 4) * 4) = MX_XT4(u[q]);
        }
        threadgroup half *wr = wb + lr * MX_LD + 2 * lb;
#if MX_FMT == 8
        MX_UNROLL
        for (int k = 0; k < MX_WV; k++) *(threadgroup half4 *)(wr + 4 * k) = half4(float4(wv[k]) * s);
#elif MX_FMT == 6
        MX_UNROLL
        for (int k = 0; k < MX_WV; k++) {
            uint q = ((wv[k] >> (4 * (kq / 2))) & 0x0F0F0F0Fu) | (((wh[k] >> (2 * kq)) & 0x03030303u) << 4);
            *(threadgroup half4 *)(wr + 4 * k) = half4((float4(as_type<uchar4>(q)) - 32.0f) * s);
        }
#else
        // byte j holds column 2j in its low nibble and 2j + 1 in its high one: four bytes are eight columns in order
        for (int k = 0; k < MX_WV; k++) {
            uchar4 by = as_type<uchar4>(wv[k]);
            float4 lo = float4(by & uchar4(15));
            float4 hi = float4(by >> uchar4(4));
            *(threadgroup half4 *)(wr + 8 * k) = half4(fma(float4(s), float4(lo.x, hi.x, lo.y, hi.y), float4(b)));
            *(threadgroup half4 *)(wr + 8 * k + 4) = half4(fma(float4(s), float4(lo.z, hi.z, lo.w, hi.w), float4(b)));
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
#if MX_SGL
                simdgroup_load(a[i], xb + (tm + 8 * MX_WM * i) * MX_LD + kk, MX_LD);
#else
                threadgroup const MX_XT *ap = xb + (tm + 8 * MX_WM * i + fm) * MX_LD + kk + fn;
                reinterpret_cast<thread MX_FE2 &>(a[i].thread_elements()) = MX_FE2(MX_FE(ap[0]), MX_FE(ap[1]));
#endif
            }
            simdgroup_barrier(mem_flags::mem_none);
            MX_UNROLL
            for (int j = 0; j < MX_TN; j++) {
#if MX_SGL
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
#if MX_GLU
    // first the gate and up sums of this lane, out of the fragments (a small body); then the SwiGLU and the stores
    float2 gs[MX_TM][MX_TN / 2], us[MX_TM][MX_TN / 2];
    MX_UNROLL
    for (int i = 0; i < MX_TM; i++) {
        MX_UNROLL
        for (int j = 0; j < MX_TN / 2; j++) {
            gs[i][j] = reinterpret_cast<thread float2 &>(acc[i][j].thread_elements());
            us[i][j] = reinterpret_cast<thread float2 &>(acc[i][j + MX_TN / 2].thread_elements());
        }
    }
#endif
    MX_UNROLL
    for (int i = 0; i < MX_TM; i++) {
        int t = t0 + tm + 8 * MX_WM * i + fm;
        if (t >= ntok) continue;
        device MX_OT *op = out + ulong(t) * ulong(ostride) + ulong(obase);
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
                float gi = g.x + (hasb != 0 ? bias[r] : 0.0f);
                float ui = u.x + (hasb != 0 ? bias[rows + r] : 0.0f);
                op[r] = MX_OT(gi / (1.0f + mx_exp(-gi)) * ui);
            }
            if (r + 1 < rows) {
                float gi = g.y + (hasb != 0 ? bias[r + 1] : 0.0f);
                float ui = u.y + (hasb != 0 ? bias[rows + r + 1] : 0.0f);
                op[r + 1] = MX_OT(gi / (1.0f + mx_exp(-gi)) * ui);
            }
        }
#else
        MX_UNROLL
        for (int j = 0; j < MX_TN; j++) {
            int r = r0 + tn + 8 * MX_WN * j + fn;
            float2 v = reinterpret_cast<thread float2 &>(acc[i][j].thread_elements());
#if MX_RES
            if (r < rows) op[r] = rp[r] + (v.x + (hasb != 0 ? bias[obase + r] : 0.0f));
            if (r + 1 < rows) op[r + 1] = rp[r + 1] + (v.y + (hasb != 0 ? bias[obase + r + 1] : 0.0f));
#else
            if (r < rows) op[r] = v.x + (hasb != 0 ? bias[obase + r] : 0.0f);
            if (r + 1 < rows) op[r + 1] = v.y + (hasb != 0 ? bias[obase + r + 1] : 0.0f);
#endif
        }
#endif
    }
}
