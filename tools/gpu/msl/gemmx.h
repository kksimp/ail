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
//   MX_BM 32 or 64 tokens, MX_BN 32, 64 or 128 rows, MX_BK 32 or 64 columns a step (the weights: 4, 8 or 16 bytes a thread)
//   MX_HMMA 1: half fragments (half x half summed in float) instead of float ones
//   MX_XF 1: the activations' tile in f32 (no rounding of the activations; not with MX_HMMA)
//   MX_SGL 1: fragments with `simdgroup_load` (B transposed) instead of element loads (with MX_HMMA and not MX_XF)
//   MX_DB 1: two sets of tiles, one barrier a step instead of two (the tiles must fit 32 KiB of threadgroup memory)
//   MX_PF 0: the step's loads after the barrier, as MLX (1, the default: issued before the previous step's products)
//   MX_XH 1: `x` is half precision in device memory (the micro-benchmark only; the Prefiller's activations are f32)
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
#ifndef MF_ORDER
#define MF_ORDER 0
#endif
#if MX_HMMA && MX_XF
#error "MX_XF needs float fragments"
#endif
#if MX_SGL && (!MX_HMMA || MX_XF)
#error "MX_SGL needs half fragments and a half activations' tile"
#endif

// accumulators a SIMD group along the tokens and the rows; padded rows of the tiles (8 halves: 16 bytes)
#define MX_TM (MX_BM / 16)
#define MX_TN (MX_BN / 16)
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

// `MF_EPI` 0, 1 or 2: the epilogues of gemmf.h (store; add to `out`; SwiGLU of the paired gate and up rows of a stacked matrix,
// `MX_BN / 16` even, so a lane's fragments j and j + 1 hold a gate row and its up row, 16 apart in the tile).
#ifndef MF_EPI
#define MF_EPI 0
#endif
#if MF_EPI == 2
// the SwiGLU's operations each rounded, as ops32.h's (no fused multiply-add, the division correctly rounded): its bits
#pragma METAL fp contract(off)
static inline int mx_glu_row(int l, int h) {
    int p = l / 32;
    int q = l % 32;
    return q < 16 ? 16 * p + q : h + 16 * p + q - 16;
}
// exp32 of ops32.h (Cephes' expf with explicit operations), so the epilogue's SwiGLU is `swiglu_tok_f32`'s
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
    return y * as_type<float>(uint(int(fx) + 127) << 23);
}
static inline float mx_swiglu(float gi, float up) { return gi / (1.0f + mx_exp(-gi)) * up; }
#define MX_ROW(l) mx_glu_row((l), rows / 2)
#else
#define MX_ROW(l) (l)
#endif
#if MF_EPI == 1
#define MX_STORE(op, v) *(op) = *(op) + (v)
#else
#define MX_STORE(op, v) *(op) = (v)
#endif

static inline float mx_scale(ushort h, int sfmt) {
    return sfmt == 1 ? as_type<float>(uint(h) << 16) : float(as_type<half>(h));
}

// The loads of the step at column `k0` into registers: this thread's activations (`u`) and weights (`wv`, with the
// scale `s` and bias `b` of their group; zeros for a row past `rows`).
#define MX_LOAD(k0)                                                                                                            \
    do {                                                                                                                       \
        for (int q = 0; q < MX_NX; q++) {                                                                                      \
            int e = int(tid) + 128 * q;                                                                                        \
            int t = t0 + e / (MX_BK / 4);                                                                                      \
            u[q] = t < ntok ? float4(*(device const MX_XIN4 *)(x + ulong(t) * ulong(cols) + ulong((k0) + e % (MX_BK / 4) * 4))) \
                            : float4(0.0f);                                                                                    \
        }                                                                                                                      \
        for (int k = 0; k < MX_WB / 4; k++) wv[k] = ((device const uint *)(wp + (k0) / 2))[k];                                 \
        int g = ((k0) + 2 * lb) / group;                                                                                       \
        s = row_in ? mx_scale(scp[g], sfmt) : 0.0f;                                                                            \
        b = row_in ? mx_scale(bip[g], sfmt) : 0.0f;                                                                            \
    } while (0)

// Buffers: 0 weights, 1 scales, 2 biases, 3 x, 4 bias, 5 out. Constants: 6 rows, 7 cols, 8 ntok, 9 group, 10 sfmt, 11 hasb,
// 12 ostride, 13 obase (as `gemm_u4f`). `cols` a multiple of `MX_BK`, `group` a multiple of 32.
kernel void gemm_mx(
    device const uchar *w [[buffer(0)]],
    device const ushort *sc [[buffer(1)]],
    device const ushort *bi [[buffer(2)]],
    device const MX_XIN *x [[buffer(3)]],
    device const float *bias [[buffer(4)]],
    device float *out [[buffer(5)]],
    constant int &rows [[buffer(6)]],
    constant int &cols [[buffer(7)]],
    constant int &ntok [[buffer(8)]],
    constant int &group [[buffer(9)]],
    constant int &sfmt [[buffer(10)]],
    constant int &hasb [[buffer(11)]],
    constant int &ostride [[buffer(12)]],
    constant int &obase [[buffer(13)]],
    uint tg [[threadgroup_position_in_grid]],
    uint tid [[thread_index_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    threadgroup MX_XT xs[MX_NB * MX_BM * MX_LD];
    threadgroup half ws[MX_NB * MX_BN * MX_LD];
    int nrt = (rows + MX_BN - 1) / MX_BN;
#if MF_ORDER == 0
    int r0 = (int(tg) % nrt) * MX_BN;
    int t0 = (int(tg) / nrt) * MX_BM;
#else
    int ntt = (ntok + MX_BM - 1) / MX_BM;
    int pan = int(tg) / (MF_ORDER * ntt);
    int left = nrt - pan * MF_ORDER;
    int pw = left < MF_ORDER ? left : MF_ORDER;
    int inp = int(tg) - pan * MF_ORDER * ntt;
    int r0 = (pan * MF_ORDER + inp % pw) * MX_BN;
    int t0 = (inp / pw) * MX_BM;
#endif
    int groups = cols / group;
    // the weights this thread dequantises: bytes `lb ..` +`MX_WB` of the step in row `lr` of the tile
    int lr = int(tid) / MX_TPR;
    int lb = (int(tid) % MX_TPR) * MX_WB;
    bool row_in = r0 + lr < rows;
    int row = MX_ROW(row_in ? r0 + lr : rows - 1);
    device const uchar *wp = w + ulong(row) * ulong(cols / 2) + ulong(lb);
    device const ushort *scp = sc + ulong(row) * ulong(groups);
    device const ushort *bip = bi + ulong(row) * ulong(groups);
    // this lane's two numbers of an 8 x 8 fragment: row `fm`, columns `fn` and `fn + 1` (MLX `BaseMMAFrag::get_coord`)
    int qid = int(lane) / 4;
    int fm = (qid & 4) + (int(lane) / 2) % 4;
    int fn = (qid & 2) * 2 + (int(lane) % 2) * 2;
    // the SIMD group's first token and row in the tile; its fragments are 16 apart
    int tm = 8 * (int(sg) / 2);
    int tn = 8 * (int(sg) % 2);
    simdgroup_float8x8 acc[MX_TM][MX_TN];
    for (int i = 0; i < MX_TM; i++)
        for (int j = 0; j < MX_TN; j++) acc[i][j] = simdgroup_float8x8(0.0f);
    float4 u[MX_NX];
    uint wv[MX_WB / 4];
    float s = 0.0f, b = 0.0f;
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
        for (int q = 0; q < MX_NX; q++) {
            int e = int(tid) + 128 * q;
            *(threadgroup MX_XT4 *)(xb + e / (MX_BK / 4) * MX_LD + e % (MX_BK / 4) * 4) = MX_XT4(u[q]);
        }
        // byte j holds column 2j in its low nibble and 2j + 1 in its high one: four bytes are eight columns in order
        threadgroup half *wr = wb + lr * MX_LD + 2 * lb;
        for (int k = 0; k < MX_WB / 4; k++) {
            uchar4 by = as_type<uchar4>(wv[k]);
            float4 lo = float4(by & uchar4(15));
            float4 hi = float4(by >> uchar4(4));
            *(threadgroup half4 *)(wr + 8 * k) = half4(fma(float4(s), float4(lo.x, hi.x, lo.y, hi.y), float4(b)));
            *(threadgroup half4 *)(wr + 8 * k + 4) = half4(fma(float4(s), float4(lo.z, hi.z, lo.w, hi.w), float4(b)));
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
#if MX_PF
        if (k0 + MX_BK < cols) MX_LOAD(k0 + MX_BK);
#endif
        for (int kk = 0; kk < MX_BK; kk += 8) {
            MX_FM a[MX_TM];
            MX_FM bm[MX_TN];
            simdgroup_barrier(mem_flags::mem_none);
            for (int i = 0; i < MX_TM; i++) {
#if MX_SGL
                simdgroup_load(a[i], xb + (tm + 16 * i) * MX_LD + kk, MX_LD);
#else
                threadgroup const MX_XT *ap = xb + (tm + 16 * i + fm) * MX_LD + kk + fn;
                reinterpret_cast<thread MX_FE2 &>(a[i].thread_elements()) = MX_FE2(MX_FE(ap[0]), MX_FE(ap[1]));
#endif
            }
            simdgroup_barrier(mem_flags::mem_none);
            for (int j = 0; j < MX_TN; j++) {
#if MX_SGL
                simdgroup_load(bm[j], wb + (tn + 16 * j) * MX_LD + kk, MX_LD, ulong2(0, 0), true);
#else
                // B's element (k fm, n fn + e) is the weight of the tile's row tn + 16 j + fn + e at column kk + fm
                threadgroup const half *bp = wb + (tn + 16 * j + fn) * MX_LD + kk + fm;
                reinterpret_cast<thread MX_FE2 &>(bm[j].thread_elements()) = MX_FE2(MX_FE(bp[0]), MX_FE(bp[MX_LD]));
#endif
            }
            simdgroup_barrier(mem_flags::mem_none);
            for (int i = 0; i < MX_TM; i++)
                for (int j = 0; j < MX_TN; j++) simdgroup_multiply_accumulate(acc[i][j], a[i], bm[j], acc[i][j]);
        }
#if MX_DB
        buf = 1 - buf;
#endif
    }
    // the results from the accumulators: token t0 + tm + 16 i + fm, rows r0 + tn + 16 j + fn and the next
    for (int i = 0; i < MX_TM; i++) {
        int t = t0 + tm + 16 * i + fm;
        if (t >= ntok) continue;
        device float *op = out + ulong(t) * ulong(ostride) + ulong(obase);
#if MF_EPI == 2
        // fragment j (even) holds gate rows `jo`, `jo + 1` of the output, fragment j + 1 their up rows
        int h = rows / 2;
        for (int j = 0; j < MX_TN; j += 2) {
            int jo = r0 / 2 + 8 * j + tn + fn;
            float2 g = reinterpret_cast<thread float2 &>(acc[i][j].thread_elements());
            float2 u = reinterpret_cast<thread float2 &>(acc[i][j + 1].thread_elements());
            if (jo < h) op[jo] = mx_swiglu(g.x + (hasb != 0 ? bias[jo] : 0.0f), u.x + (hasb != 0 ? bias[h + jo] : 0.0f));
            if (jo + 1 < h)
                op[jo + 1] = mx_swiglu(g.y + (hasb != 0 ? bias[jo + 1] : 0.0f), u.y + (hasb != 0 ? bias[h + jo + 1] : 0.0f));
        }
#else
        for (int j = 0; j < MX_TN; j++) {
            int r = r0 + tn + 16 * j + fn;
            float2 v = reinterpret_cast<thread float2 &>(acc[i][j].thread_elements());
            if (r < rows) MX_STORE(op + r, v.x + (hasb != 0 ? bias[obase + r] : 0.0f));
            if (r + 1 < rows) MX_STORE(op + r + 1, v.y + (hasb != 0 ? bias[obase + r + 1] : 0.0f));
        }
#endif
    }
}
