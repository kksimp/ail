// The float batched product of prefill (std.gpu.55, ADR 1468): an MLX 4-bit matrix (`rows` rows of `rb` bytes, byte j of a row
// holding the columns 2j in its low nibble and 2j + 1 in its high one; the 16-bit scale and bias of group `g` of a row at
// `row * groups + g`, `group` columns a group) by the `ntok` tokens of `x` (f32, token-major: token t's `cols` numbers from
// `t * cols`), into `out` (token-major: `out[t * rows + row]`), plus `bias[row]` where `hasb`. The weights are dequantised once
// a tile into threadgroup memory and multiplied by a tile of tokens with SIMD-group matrices (8 x 8, f32), so a weight is
// read once for 32 tokens, where the integer product of the batch reads it once a token's digit and the fold then walks every
// group again.
//
// Tile: a threadgroup of 128 threads (4 SIMD groups) makes `MF_BT` tokens (8, 16, 32 or 64) x 64 rows. With 32 or 64, SIMD group s
// makes the tokens `MF_BT / 2 * (s % 2)` .. +`MF_BT / 2` of rows 32 * (s / 2) .. +32 (2 x 4 or 4 x 4 accumulators, each of the
// 8 x 8 blocks it loads used 4 times); with 8, the 8 tokens of rows 16 * s .. +16 (1 x 2). A step takes 32 columns: the threads load the tile's activations and 8 bytes of weights each (16
// weights of one group, as `group` is a multiple of 32) into threadgroup memory, then each SIMD group makes its products of
// 8 x 8 matrices for each of the 4 slices of 8 columns. Tokens past `ntok` and rows past `rows` are zeros and are not written.
#include <metal_stdlib>
#include <metal_simdgroup_matrix>
using namespace metal;

#ifndef MF_BT
#define MF_BT 32
#endif
// threads a threadgroup (`MF_NTHR`, 128 or 256 for the 64-row tile of an MLX matrix; SIMD groups `MF_NSG`)
#ifndef MF_NTHR
#define MF_NTHR 128
#endif
#define MF_NSG (MF_NTHR / 32)
// SIMD groups along the tokens of the tile (`MF_NT`; the others along its rows) and the 8 x 8 blocks of a SIMD group
#if MF_BT == 8
#define MF_NT 1
#else
#define MF_NT 2
#endif
// rows a tile (`MF_BR`, 64 or 32) and columns a step (`MF_BK`, 32 or 128; `cols` a multiple of it): 64 x 32 by default, 32 x 128
// for a few tokens (four times the columns between two barriers, each thread loading 16 bytes of weights a step)
#ifndef MF_BR
#define MF_BR 64
#endif
#ifndef MF_BK
#define MF_BK 32
#endif
#define MF_SGT (MF_BT / (8 * MF_NT))
#define MF_SGR (MF_BR / (8 * (MF_NSG / MF_NT)))
#define MF_LD (MF_BK + 8)
// log2 of the float4s of a token's step (`MF_BK / 4`): the activations' loads index by shifts and masks, as a signed division
// by a constant is a whole division sequence in the translated kernels
#if MF_BK == 128
#define MF_XSH 5
#elif MF_BK == 64
#define MF_XSH 4
#else
#define MF_XSH 3
#endif
// threads a row and bytes of weights a thread loads each step
#define MF_TPR (MF_NTHR / MF_BR)
#define MF_WB (MF_BK / 2 / MF_TPR)
// `MF_HALFW` 1: the dequantised weights kept as half-precision numbers in threadgroup memory (the precision of MLX's own
// half-precision products), which halves their memory, so more threadgroups fit on a core; the activations stay f32
#ifndef MF_HALFW
#define MF_HALFW 0
#endif
#if MF_HALFW
#define MF_WT half
#define MF_WM simdgroup_half8x8
#else
#define MF_WT float
#define MF_WM simdgroup_float8x8
#endif
// `MF_HALFX` 1: the activations' tile in half precision too (the precision of the half-activation mode's own products)
#ifndef MF_HALFX
#define MF_HALFX 0
#endif
#if MF_HALFX
#define MF_XT half
#define MF_XT4 half4
#define MF_XM simdgroup_half8x8
#else
#define MF_XT float
#define MF_XT4 float4
#define MF_XM simdgroup_float8x8
#endif
// threadgroup memory in floats: the tiles of a step, or after the last step the `MF_BT * MF_BR` results, whichever is larger
#define MF_XOFF ((MF_BT * MF_LD * sizeof(MF_XT) + 15) / 16 * 4)
#define MF_TILES (MF_XOFF + (MF_BR * MF_LD * sizeof(MF_WT) + 3) / 4)
#define MF_SMEM (MF_TILES > MF_BT * MF_BR ? MF_TILES : MF_BT * MF_BR)
#ifndef MF_NAME
#define MF_NAME gemm_u4f
#endif
// `MF_ORDER`: the order of the tiles. 0: threadgroup `tg` is row tile `tg % nrt` of token tile `tg / nrt` (a token tile's row
// tiles side by side). N > 0: panels of N row tiles, each panel's tiles for every token tile in turn (a row tile's token tiles
// side by side, its weights reused from the cache over a large batch)
#ifndef MF_ORDER
#define MF_ORDER 0
#endif

static inline float mf_scale(ushort h, int sfmt) {
    return sfmt == 1 ? as_type<float>(uint(h) << 16) : float(as_type<half>(h));
}

// `MF_FMT`: the matrix's format. 0 MLX 4-bit (above). 4 GGUF Q4_K: rows of `cols / 256` blocks of 144 bytes (d and dmin,
// halves; 12 bytes of 6-bit scales and mins of 8 sub-blocks of 32; 128 bytes where chunk c holds sub-block 2c in its low
// nibbles and 2c + 1 in its high ones), weight = d * sc[j] * q - dmin * m[j]. 6 GGUF Q6_K: blocks of 210 bytes (ql 128, qh 64,
// 16 i8 scales, d), weight `i` of a block (half n = i / 128, k = i % 128 / 32, l = i % 32) = d * sc[8n + l / 16 + 2k] * (q - 32)
// with q the low (k < 2) or high nibble of ql[64n + 32 (k % 2) + l] and bits 2k, 2k + 1 of qh[32n + l] on top. A step of 32
// columns is one sub-block (Q4_K) or one k of a half (Q6_K); a thread unpacks 16 of its weights.
#ifndef MF_FMT
#define MF_FMT 0
#endif
// `MF_WPACK` 1: a K format's weights of a step by `wp_kweights` (wpack.h: the same numbers, fewer instructions); 0 `mf_kweights`
#ifndef MF_WPACK
#define MF_WPACK 0
#endif
#if MF_WPACK
#include "wpack.h"
#define MF_KWEIGHTS wp_kweights
#else
#define MF_KWEIGHTS mf_kweights
#endif

// `MF_EPI`: the epilogue (std.gpu.55, the fusions of a prompt pass; `AIL_GPU_FUSE=0` keeps 0). 0 stores the product (plus the
// bias). 1 adds it to what `out` holds (`out += product + bias`: the residual add of the attention's or the feed-forward's
// output, in place, the bits of a store then `add_f32`). 2 is SwiGLU of a stacked gate and up matrix (`rows` = 2 h, gate rows
// 0 .. h, up rows h .. 2 h, h a multiple of 16): a tile's local row L (16 p + w, w < 32) is gate row 16 p + w for w < 16 and up
// row h + 16 p + w - 16 after, so a tile holds the pairs; `out[t * ostride + j] = silu(gate) * up` as `swiglu_tok_f32` (only h
// numbers a token; `obase` 0). In the K formats the up rows are read from buffer 1 from row `sfmt` (the same buffer from row h
// for a matrix of one part, or the up part's from 0).
#ifndef MF_EPI
#define MF_EPI 0
#endif
#if MF_EPI == 2
// the SwiGLU's operations each rounded, as ops32.h's (no fused multiply-add, the division correctly rounded): its bits
#pragma METAL fp contract(off)
static inline int mf_glu_row(int l, int h) {
    int p = l / 32;
    int q = l % 32;
    return q < 16 ? 16 * p + q : h + 16 * p + q - 16;
}
// exp32 of ops32.h (Cephes' expf with explicit operations), so the epilogue's SwiGLU is `swiglu_tok_f32`'s
static inline float mf_exp(float x) {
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
#endif
// The epilogue of a tile whose results are in threadgroup memory `cs` (`BR` floats a token): tokens `t0 ..`, rows `r0 ..`,
// into `OUTP` (`out`, or a split-K copy's slab), the bias added where `HB`.
#if MF_EPI == 1
#define MF_STORE(op, v) *(op) = *(op) + (v)
#else
#define MF_STORE(op, v) *(op) = (v)
#endif
#if MF_EPI == 2
#define MF_EPILOGUE(BR, NTHR, OUTP, HB)                                                                                        \
    for (int e = int(tid); e < MF_BT * (BR) / 2; e += (NTHR)) {                                                                \
        int tl = e / ((BR) / 2);                                                                                               \
        int q = e % ((BR) / 2);                                                                                                \
        int lg = q / 16 * 32 + q % 16;                                                                                         \
        int t = t0 + tl;                                                                                                       \
        int j = r0 / 2 + q;                                                                                                    \
        int h = rows / 2;                                                                                                      \
        if (t < ntok && j < h) {                                                                                               \
            float gi = cs[tl * (BR) + lg] + ((HB) ? bias[j] : 0.0f);                                                           \
            float up = cs[tl * (BR) + lg + 16] + ((HB) ? bias[h + j] : 0.0f);                                                  \
            (OUTP)[ulong(t) * ulong(ostride) + ulong(j)] = gi / (1.0f + mf_exp(-gi)) * up;                                     \
        }                                                                                                                      \
    }
#else
#define MF_EPILOGUE(BR, NTHR, OUTP, HB)                                                                                        \
    for (int e = int(tid); e < MF_BT * (BR); e += (NTHR)) {                                                                    \
        int t = t0 + e / (BR);                                                                                                 \
        int r = r0 + e % (BR);                                                                                                 \
        if (t < ntok && r < rows) {                                                                                            \
            device float *ep = (OUTP) + ulong(t) * ulong(ostride) + ulong(obase + r);                                          \
            MF_STORE(ep, cs[e] + ((HB) ? bias[obase + r] : 0.0f));                                                             \
        }                                                                                                                      \
    }
#endif
// The row of the matrix that the tile's local row `l` reads (MF_EPI 2 pairs the gate and up rows), and its first byte
#if MF_EPI == 2
#define MF_ROW(l) mf_glu_row((l), rows / 2)
#else
#define MF_ROW(l) (l)
#endif
#if MF_FMT == 0
#define MF_ROWP(row) (w + ulong(row) * ulong(rb) + ulong(lb))
#elif MF_EPI == 2
#define MF_ROWP(row)                                                                                                           \
    ((row) < rows / 2 ? w + ulong(row) * ulong(cols / 256 * (MF_FMT == 4 ? 144 : 210))                                         \
                      : (device const uchar *)sc + ulong((row) - rows / 2 + sfmt) * ulong(cols / 256 * (MF_FMT == 4 ? 144 : 210)))
#else
#define MF_ROWP(row) (w + ulong(row) * ulong(cols / 256 * (MF_FMT == 4 ? 144 : 210)))
#endif

// The 16 weights of columns `k0 + 16 hh ..` of the row at `rp` (its first byte) in a K format, into `v`; zeros unless `in`.
static inline void mf_kweights(device const uchar *rp, int k0, int hh, bool in, thread float *v) {
    int blk = k0 / 256;
    int i = k0 % 256;
#if MF_FMT == 4
    device const uchar *bp = rp + ulong(blk) * 144ul;
    device const uint *hw = (device const uint *)bp;
    uint h0 = hw[0], h1 = hw[1], h2 = hw[2], h3 = hw[3];
    int j = i / 32;
    int k = (j & 3) * 8;
    uint sj, mj;
    if (j < 4) {
        sj = (h1 >> k) & 63u;
        mj = (h2 >> k) & 63u;
    } else {
        sj = ((h3 >> k) & 15u) | (((h1 >> (k + 6)) & 3u) << 4);
        mj = ((h3 >> (k + 4)) & 15u) | (((h2 >> (k + 6)) & 3u) << 4);
    }
    float d = float(as_type<half>(ushort(h0 & 0xFFFFu))) * float(sj);
    float m = float(as_type<half>(ushort(h0 >> 16))) * float(mj);
    uint4 q = *(device const uint4 *)(bp + 16 + 32 * (j / 2) + 16 * hh);
    uint sh = (j & 1) * 4;
    for (int e = 0; e < 4; e++)
        for (int b = 0; b < 4; b++) v[4 * e + b] = fma(d, float((q[e] >> (8 * b + sh)) & 15u), -m);
#else
    device const uchar *bp = rp + ulong(blk) * 210ul;
    int n = i / 128;
    int k = i % 128 / 32;
    int l0 = 16 * hh;
    float d = float(as_type<half>(ushort(uint(bp[208]) | (uint(bp[209]) << 8))));
    float sc = d * float(as_type<char>(bp[192 + 8 * n + hh + 2 * k]));
    device const uchar *ql = bp + 64 * n + 32 * (k % 2) + l0;
    device const uchar *qh = bp + 128 + 32 * n + l0;
    int qs = 4 * (k / 2);
    for (int e = 0; e < 16; e++) {
        int q = ((ql[e] >> qs) & 15) | (((qh[e] >> (2 * k)) & 3) << 4);
        v[e] = sc * float(q - 32);
    }
#endif
    if (!in)
        for (int e = 0; e < 16; e++) v[e] = 0.0f;
}

// Buffers: 0 weights, 1 scales, 2 biases, 3 x, 4 bias, 5 out. Constants: 6 rows, 7 cols, 8 ntok, 9 group, 10 sfmt, 11 hasb,
// 12 ostride, 13 obase: row `r` of token `t` goes to `out[t * ostride + obase + r]` and adds `bias[obase + r]` (a part of a
// stacked matrix; `rows` and 0 for a whole one). The K formats leave 1, 2, 9 and 10 unused.
kernel void MF_NAME(
    device const uchar *w [[buffer(0)]],
    device const ushort *sc [[buffer(1)]],
    device const ushort *bi [[buffer(2)]],
    device const float *x [[buffer(3)]],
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
    uint sg [[simdgroup_index_in_threadgroup]]) {
    // the tiles of a step; after the last step, the results
    threadgroup float smem[MF_SMEM];
    threadgroup MF_XT *xs = (threadgroup MF_XT *)smem;
    threadgroup MF_WT *ws = (threadgroup MF_WT *)(smem + MF_XOFF);
    threadgroup float *cs = smem;
    int nrt = (rows + MF_BR - 1) / MF_BR;
#if MF_ORDER == 0
    int r0 = (int(tg) % nrt) * MF_BR;
    int t0 = (int(tg) / nrt) * MF_BT;
#else
    // panels of `MF_ORDER` row tiles: a panel's tiles for every token tile in turn, so a row tile's weights are read by
    // neighbouring threadgroups (the last panel may be narrower)
    int ntt = (ntok + MF_BT - 1) / MF_BT;
    int pan = int(tg) / (MF_ORDER * ntt);
    int left = nrt - pan * MF_ORDER;
    int pw = left < MF_ORDER ? left : MF_ORDER;
    int inp = int(tg) - pan * MF_ORDER * ntt;
    int r0 = (pan * MF_ORDER + inp % pw) * MF_BR;
    int t0 = (inp / pw) * MF_BT;
#endif
    int groups = cols / group;
    int rb = cols / 2;
    // this thread's loads: weights of row `lr`, bytes `lb ..` +8 of the step; activations as float4s `e`, `e + 128`, ...
    int lr = int(tid) / MF_TPR;
    int lb = (int(tid) % MF_TPR) * MF_WB;
    bool row_in = r0 + lr < rows;
    int row = MF_ROW(row_in ? r0 + lr : rows - 1);
    device const uchar *wp = MF_ROWP(row);
    int st = int(sg) % MF_NT * (8 * MF_SGT);
    int sr = int(sg) / MF_NT * (8 * MF_SGR);
    simdgroup_float8x8 acc[MF_SGT][MF_SGR];
    for (int i = 0; i < MF_SGT; i++)
        for (int j = 0; j < MF_SGR; j++) acc[i][j] = simdgroup_float8x8(0.0f);
    for (int k0 = 0; k0 < cols; k0 += MF_BK) {
        float4 u[(MF_BT * MF_BK / 4 + MF_NTHR - 1) / MF_NTHR];
        for (int q = 0; q < (MF_BT * MF_BK / 4 + MF_NTHR - 1) / MF_NTHR; q++) {
            int e = int(tid) + MF_NTHR * q;
            int t = t0 + int(uint(e) >> MF_XSH);
            u[q] = e < MF_BT * MF_BK / 4 && t < ntok ? *(device const float4 *)(x + ulong(t) * ulong(cols) + ulong(k0 + int(uint(e) & uint(MF_BK / 4 - 1)) * 4)) : float4(0.0f);
        }
#if MF_FMT == 0
        uint wv[MF_WB / 4];
        for (int k = 0; k < MF_WB / 4; k++) wv[k] = ((device const uint *)(wp + k0 / 2))[k];
        int g = (k0 + 2 * lb) / group;
        float s = row_in ? mf_scale(sc[row * groups + g], sfmt) : 0.0f;
        float b = row_in ? mf_scale(bi[row * groups + g], sfmt) : 0.0f;
#else
        float kv[16];
        MF_KWEIGHTS(wp, k0, int(tid & 1u), row_in, kv);
#endif
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (int q = 0; q < (MF_BT * MF_BK / 4 + MF_NTHR - 1) / MF_NTHR; q++) {
            int e = int(tid) + MF_NTHR * q;
            if (e < MF_BT * MF_BK / 4) *(threadgroup MF_XT4 *)(xs + int(uint(e) >> MF_XSH) * MF_LD + int(uint(e) & uint(MF_BK / 4 - 1)) * 4) = MF_XT4(u[q]);
        }
        threadgroup MF_WT *wr = ws + lr * MF_LD + 2 * lb;
#if MF_FMT != 0
        for (int e = 0; e < 16; e++) wr[e] = MF_WT(kv[e]);
#else
        for (int k = 0; k < MF_WB / 4; k++) {
            uint wd = wv[k];
            for (int j = 0; j < 4; j++) {
                uint byte = (wd >> (8 * j)) & 0xFFu;
                wr[8 * k + 2 * j] = MF_WT(fma(s, float(byte & 15u), b));
                wr[8 * k + 2 * j + 1] = MF_WT(fma(s, float(byte >> 4), b));
            }
        }
#endif
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (int kk = 0; kk < MF_BK; kk += 8) {
            MF_XM a[MF_SGT];
            MF_WM bm[MF_SGR];
            for (int i = 0; i < MF_SGT; i++) simdgroup_load(a[i], xs + (st + 8 * i) * MF_LD + kk, MF_LD);
            for (int j = 0; j < MF_SGR; j++) simdgroup_load(bm[j], ws + (sr + 8 * j) * MF_LD + kk, MF_LD, ulong2(0, 0), true);
            for (int i = 0; i < MF_SGT; i++)
                for (int j = 0; j < MF_SGR; j++) simdgroup_multiply_accumulate(acc[i][j], a[i], bm[j], acc[i][j]);
        }
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    for (int i = 0; i < MF_SGT; i++)
        for (int j = 0; j < MF_SGR; j++) simdgroup_store(acc[i][j], cs + (st + 8 * i) * MF_BR + sr + 8 * j, MF_BR);
    threadgroup_barrier(mem_flags::mem_threadgroup);
    MF_EPILOGUE(MF_BR, MF_NTHR, out, hasb != 0)
}

#ifdef MF_COOP
// The same product with 16 x 16 cooperative matrices (std.gpu.55 and std.gpu.61, Vulkan with `VK_KHR_cooperative_matrix`
// only; Metal never defines `MF_COOP`): the tensor cores' half products summed in `float`, where `MF_NAME` makes each 8 x 8
// product of a SIMD group with shuffles. Buffers, constants, formats (`MF_FMT`), the tile of `MF_BT` tokens (32 or 64) by 64
// rows, the steps of 32 columns, the tile order (`MF_ORDER`) and the threadgroup of 128 threads are those of `MF_NAME` with
// `MF_HALFW` and `MF_HALFX`: the weights and the activations of a step are rounded to half precision in threadgroup memory.
// SIMD group s makes the tokens `MF_BT / 2 * (s % 2)` .. +`MF_BT / 2` of rows 32 * (s / 2) .. +32 (`MF_BT / 32` x 2
// accumulators); a step is two products of 16 columns. Rows of the tiles are `MC_LD` halves (80 bytes, a multiple of 16).
#define MC_LD 40
#ifndef MC_H16
#define MC_H16 0
#endif
#define MC_CT (MF_BT / 32)
#ifndef MF_PIPE
#define MF_PIPE 0
#endif
#if MF_PIPE == 0
kernel void gemm_c16(
    device const uchar *w [[buffer(0)]],
    device const ushort *sc [[buffer(1)]],
    device const ushort *bi [[buffer(2)]],
    device const float *x [[buffer(3)]],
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
    uint gs [[threads_per_grid]]) {
    threadgroup half xs[MF_BT * MC_LD];
    threadgroup half ws[64 * MC_LD];
    threadgroup float cs[MF_BT * 64];
    int nrt = (rows + 63) / 64;
    // split-K (std.gpu.55): `nsplit` copies of the grid, copy `ks` summing the columns `kbeg .. kend` (whole steps) into slab
    // `ks` of `out` (`ntok * ostride` numbers a slab, the bias in slab 0 only), which `splitk_sum` adds. One copy is the whole
    // product. The copies are counted from the grid's threads, so the constants and the pipeline stay those of one.
    int ntiles = nrt * ((ntok + MF_BT - 1) / MF_BT);
    int nsplit = int(gs) / (128 * ntiles);
    int ks = int(tg) / ntiles;
    int tgi = int(tg) - ks * ntiles;
    int kstep = (cols / 32 + nsplit - 1) / nsplit * 32;
    int kbeg = ks * kstep;
    int kend = min(cols, kbeg + kstep);
    device float *op = out + ulong(ks) * ulong(ntok) * ulong(ostride);
#if MF_ORDER == 0
    int r0 = (tgi % nrt) * 64;
    int t0 = (tgi / nrt) * MF_BT;
#else
    int ntt = (ntok + MF_BT - 1) / MF_BT;
    int pan = tgi / (MF_ORDER * ntt);
    int left = nrt - pan * MF_ORDER;
    int pw = left < MF_ORDER ? left : MF_ORDER;
    int inp = tgi - pan * MF_ORDER * ntt;
    int r0 = (pan * MF_ORDER + inp % pw) * 64;
    int t0 = (inp / pw) * MF_BT;
#endif
    int groups = cols / group;
    int rb = cols / 2;
    // this thread's loads: 16 weights of row `lr` (bytes `lb ..` +8 of the step); activations as float4s `tid + 128 q`
    int lr = int(tid) / 2;
    int lb = (int(tid) % 2) * 8;
    bool row_in = r0 + lr < rows;
    int row = MF_ROW(row_in ? r0 + lr : rows - 1);
    device const uchar *wp = MF_ROWP(row);
    int st = int(sg) % 2 * (MF_BT / 2);
    int sr = int(sg) / 2 * 32;
    coop_float16x16_acc acc[MC_CT][2];
    for (int i = 0; i < MC_CT; i++)
        for (int j = 0; j < 2; j++) acc[i][j] = coop_float16x16_acc(0.0f);
#if MC_H16
    // `MC_H16` columns (a multiple of 32) summed in `half` accumulators, the tensor cores' fast form on GeForce GPUs, then
    // added into the `float` ones (std.gpu.61, `AIL_GPU_VK_F16ACC`)
    coop_half16x16_acc hacc[MC_CT][2];
    for (int i = 0; i < MC_CT; i++)
        for (int j = 0; j < 2; j++) hacc[i][j] = coop_half16x16_acc(0.0f);
#define MC_ACC hacc
#else
#define MC_ACC acc
#endif
    for (int k0 = kbeg; k0 < kend; k0 += 32) {
        float4 u[MF_BT / 16];
        for (int q = 0; q < MF_BT / 16; q++) {
            uint e = tid + 128u * uint(q);
            int t = t0 + int(e >> 3);
            u[q] = t < ntok ? *(device const float4 *)(x + ulong(t) * ulong(cols) + ulong(k0 + int(e & 7u) * 4)) : float4(0.0f);
        }
        float kv[16];
#if MF_FMT == 0
        uint wv[2];
        for (int k = 0; k < 2; k++) wv[k] = ((device const uint *)(wp + k0 / 2))[k];
        int g = (k0 + 2 * lb) / group;
        float s = row_in ? mf_scale(sc[row * groups + g], sfmt) : 0.0f;
        float b = row_in ? mf_scale(bi[row * groups + g], sfmt) : 0.0f;
        for (int k = 0; k < 2; k++) {
            for (int j = 0; j < 4; j++) {
                uint byte = (wv[k] >> (8 * j)) & 0xFFu;
                kv[8 * k + 2 * j] = fma(s, float(byte & 15u), b);
                kv[8 * k + 2 * j + 1] = fma(s, float(byte >> 4), b);
            }
        }
#else
        MF_KWEIGHTS(wp, k0, int(tid & 1u), row_in, kv);
#endif
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (int q = 0; q < MF_BT / 16; q++) {
            uint e = tid + 128u * uint(q);
            int at = int(e >> 3) * MC_LD + int(e & 7u) * 4;
            xs[at] = half(u[q].x);
            xs[at + 1] = half(u[q].y);
            xs[at + 2] = half(u[q].z);
            xs[at + 3] = half(u[q].w);
        }
        int wat = lr * MC_LD + 2 * lb;
        for (int e = 0; e < 16; e++) ws[wat + e] = half(kv[e]);
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (int kk = 0; kk < 32; kk += 16) {
            coop_half16x16_a a[MC_CT];
            coop_half16x16_b bm[2];
            for (int i = 0; i < MC_CT; i++) coop_load(a[i], xs + (st + 16 * i) * MC_LD + kk, MC_LD, 0);
            // the weights' tile holds rows of the matrix, which are the columns of the product's B: column-major
            for (int j = 0; j < 2; j++) coop_load(bm[j], ws + (sr + 16 * j) * MC_LD + kk, MC_LD, 1);
            for (int i = 0; i < MC_CT; i++)
                for (int j = 0; j < 2; j++) coop_multiply_accumulate(MC_ACC[i][j], a[i], bm[j], MC_ACC[i][j]);
        }
#if MC_H16
        if ((k0 + 32) % MC_H16 == 0 || k0 + 32 >= kend) {
            for (int i = 0; i < MC_CT; i++)
                for (int j = 0; j < 2; j++) {
                    coop_add(acc[i][j], hacc[i][j]);
                    hacc[i][j] = coop_half16x16_acc(0.0f);
                }
        }
#endif
    }
    for (int i = 0; i < MC_CT; i++)
        for (int j = 0; j < 2; j++) coop_store(acc[i][j], cs + (st + 16 * i) * 64 + sr + 16 * j, 64, 0);
    threadgroup_barrier(mem_flags::mem_threadgroup);
    MF_EPILOGUE(64, 128, op, hasb != 0 && ks == 0)
}
#else
// The pipelined form (`MF_PIPE` 1, std.gpu.55; `AIL_GPU_C16_PIPE=0` keeps the form above): the same products and sums, so
// the same results bit for bit, with the steps overlapped. Two sets of tiles in threadgroup memory: step s's activations and
// weights are converted into set s % 2 from registers, one barrier, then the device loads of step s + 1 are issued into
// registers and step s's products run while they are in flight. The barrier of step s + 1 also orders the stores into set
// (s + 1) % 2 after every SIMD group's step-(s - 1) reads of it, so a step has one barrier where the form above has two and
// waits for its loads. The loads are 16 bytes (`float4`, `uint4`) where the layout allows, with addresses worked out once
// before the loop; tokens and rows past the edge are clamped to the last one rather than zeroed, as their products land
// only in results that are not written. The tile is `MF_BT` tokens (32, 64 or 128) by `MP_BR` rows (64 or 128; 128 for the
// MLX and Q4_K formats, each thread then unpacking a whole row of a step): SIMD group s makes tokens `MF_BT / 2 * (s % 2)`
// .. +`MF_BT / 2` of rows `MP_BR / 2 * (s / 2)` .. +`MP_BR / 2`. More tokens a tile unpack each weight for more products,
// more rows read each activation for more. After the loop each SIMD group writes its results through 16 x 16 floats (`cs`,
// 2 KB: SIMD groups 0 and 2, then 1 and 3).
#ifndef MP_BR
#define MP_BR 64
#endif
#define MP_NX (MF_BT / 16)
#define MP_XS (MF_BT * MC_LD)
#define MP_STAGE (MP_XS + MP_BR * MC_LD)
#define MP_CR (MP_BR / 32)
#define MP_NU (MP_BR / 64)
#if MF_EPI == 2
#define MP_CW 512
#else
#define MP_CW 256
#endif
kernel void gemm_c16(
    device const uchar *w [[buffer(0)]],
    device const ushort *sc [[buffer(1)]],
    device const ushort *bi [[buffer(2)]],
    device const float *x [[buffer(3)]],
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
    uint gs [[threads_per_grid]]) {
    // two sets of tiles, and 16 x 16 results for two SIMD groups (two each for SwiGLU: a gate block and its up block)
    threadgroup half tl[2 * MP_STAGE];
    threadgroup float cs[2 * MP_CW];
    int nrt = (rows + MP_BR - 1) / MP_BR;
    // split-K (std.gpu.55), as the form above: copy `ks` of `nsplit` sums the steps `kbeg .. kend` into slab `ks` of `out`
    int ntiles = nrt * ((ntok + MF_BT - 1) / MF_BT);
    int nsplit = int(gs) / (128 * ntiles);
    int ks = int(tg) / ntiles;
    int tgi = int(tg) - ks * ntiles;
    int kstep = (cols / 32 + nsplit - 1) / nsplit * 32;
    int kbeg = min(cols, ks * kstep);
    int kend = min(cols, kbeg + kstep);
    device float *op = out + ulong(ks) * ulong(ntok) * ulong(ostride);
#if MF_ORDER == 0
    int r0 = (tgi % nrt) * MP_BR;
    int t0 = (tgi / nrt) * MF_BT;
#else
    int ntt = (ntok + MF_BT - 1) / MF_BT;
    int pan = tgi / (MF_ORDER * ntt);
    int left = nrt - pan * MF_ORDER;
    int pw = left < MF_ORDER ? left : MF_ORDER;
    int inp = tgi - pan * MF_ORDER * ntt;
    int r0 = (pan * MF_ORDER + inp % pw) * MP_BR;
    int t0 = (inp / pw) * MF_BT;
#endif
    int it = int(tid);
    // weights: unit u (16 weights, half `hh0 + u` of a step's 32 columns) of row `lr`; activations: float4 `q` is token
    // `it / 8 + 16 q` of the tile, columns `it % 8 * 4` .. +4. Shifts and masks, not divisions: these indices are >= 0.
    int lr = MP_BR == 64 ? it >> 1 : it;
    int hh0 = MP_BR == 64 ? it & 1 : 0;
    // the matrix's row (`MF_ROW`: SwiGLU's tiles pair the gate and up rows)
    int row = MF_ROW(min(r0 + lr, rows - 1));
    int xo[MP_NX];
    for (int q = 0; q < MP_NX; q++) xo[q] = min(t0 + (it >> 3) + 16 * q, ntok - 1) * cols + (it & 7) * 4;
    int xa = (it >> 3) * MC_LD + (it & 7) * 4;
    int wa = MP_XS + lr * MC_LD + 16 * hh0;
#if MF_FMT == 0
    int groups = cols / group;
    int gsteps = group / 32;
    device const uchar *wp = w + ulong(row) * ulong(cols / 2) + ulong(8 * hh0);
    device const ushort *scp = sc + row * groups;
    device const ushort *bip = bi + row * groups;
    // the group of the step being loaded, and its steps left
    int gl = kbeg / group;
    int gleft = gsteps - (kbeg >> 5) % gsteps;
    uint2 wv[MP_NU];
    ushort sv, bv;
#elif MF_FMT == 4
    device const uchar *wp = MF_ROWP(row);
    uint4 hv;
    uint4 qv[MP_NU];
#elif MF_WPACK
    // `wp_q6` of wpack.h: a unit's 16 bytes of ql and of qh as five aligned words each, and the step's two scale bytes
    device const uchar *wp = MF_ROWP(row);
    uint4 qlw[MP_NU], qhw[MP_NU];
    ushort dv, spv;
#else
    device const uchar *wp = MF_ROWP(row);
    ushort qlv[8 * MP_NU], qhv[8 * MP_NU];
    ushort dv;
    uchar scv[MP_NU];
#endif
    float4 u[MP_NX];
    int st = int(sg) % 2 * (MF_BT / 2);
    int sr = int(sg) / 2 * (MP_BR / 2);
    coop_float16x16_acc acc[MC_CT][MP_CR];
    for (int i = 0; i < MC_CT; i++)
        for (int j = 0; j < MP_CR; j++) acc[i][j] = coop_float16x16_acc(0.0f);
#if MC_H16
    // `MC_H16` columns summed in `half` accumulators, then added into the `float` ones, as the form above
    coop_half16x16_acc hacc[MC_CT][MP_CR];
    for (int i = 0; i < MC_CT; i++)
        for (int j = 0; j < MP_CR; j++) hacc[i][j] = coop_half16x16_acc(0.0f);
#define MC_ACC hacc
#else
#define MC_ACC acc
#endif
    // the device loads of the step at column `kl` go to registers, converted a step later
    int kl = kbeg;
    int nst = (kend - kbeg) >> 5;
    for (int step = 0; step <= nst; step++) {
        if (step > 0) {
            // convert the registers of step - 1 into set (step - 1) % 2
            threadgroup half *ts = tl + ((step - 1) & 1) * MP_STAGE;
            for (int q = 0; q < MP_NX; q++) {
                threadgroup half *xp = ts + xa + 16 * q * MC_LD;
                xp[0] = half(u[q].x);
                xp[1] = half(u[q].y);
                xp[2] = half(u[q].z);
                xp[3] = half(u[q].w);
            }
#if MF_FMT == 0
            float s = mf_scale(sv, sfmt);
            float b = mf_scale(bv, sfmt);
#elif MF_FMT == 4
            int j = ((kl - 32) >> 5) & 7;
            int k = (j & 3) * 8;
            uint sj, mj;
            if (j < 4) {
                sj = (hv.y >> k) & 63u;
                mj = (hv.z >> k) & 63u;
            } else {
                sj = ((hv.w >> k) & 15u) | (((hv.y >> (k + 6)) & 3u) << 4);
                mj = ((hv.w >> (k + 4)) & 15u) | (((hv.z >> (k + 6)) & 3u) << 4);
            }
            float d = float(as_type<half>(ushort(hv.x & 0xFFFFu))) * float(sj);
            float m = float(as_type<half>(ushort(hv.x >> 16))) * float(mj);
            uint sh = uint(j & 1) * 4u;
#else
            int i6 = (kl - 32) & 255;
            int k = (i6 >> 5) & 3;
            int qs = 4 * (k >> 1);
            float d6 = float(as_type<half>(dv));
#endif
            for (int un = 0; un < MP_NU; un++) {
                float kv[16];
#if MF_FMT == 0
                for (int k = 0; k < 2; k++) {
                    for (int j = 0; j < 4; j++) {
                        uint byte = (wv[un][k] >> (8 * j)) & 0xFFu;
                        kv[8 * k + 2 * j] = fma(s, float(byte & 15u), b);
                        kv[8 * k + 2 * j + 1] = fma(s, float(byte >> 4), b);
                    }
                }
#elif MF_FMT == 4 && MF_WPACK
                wp_q4(qv[un], d, m, sh, kv);
#elif MF_FMT == 4
                for (int e = 0; e < 4; e++)
                    for (int b = 0; b < 4; b++)
                        kv[4 * e + b] = fma(d, float((qv[un][e] >> (8u * uint(b) + sh)) & 15u), -m);
#elif MF_WPACK
                float sc6 = d6 * float(as_type<char>(uchar((uint(spv) >> (8u * uint(hh0 + un))) & 0xFFu)));
                wp_q6(qlw[un], qhw[un], uint(k), sc6, kv);
#else
                float sc6 = d6 * float(as_type<char>(scv[un]));
                for (int e = 0; e < 16; e++) {
                    int qb = (e & 1) * 8;
                    int q = ((int(qlv[8 * un + (e >> 1)]) >> (qb + qs)) & 15) | (((int(qhv[8 * un + (e >> 1)]) >> (qb + 2 * k)) & 3) << 4);
                    kv[e] = sc6 * float(q - 32);
                }
#endif
                for (int e = 0; e < 16; e++) ts[wa + 16 * un + e] = half(kv[e]);
            }
            threadgroup_barrier(mem_flags::mem_threadgroup);
        }
        if (step < nst) {
            // issue this step's device loads (clamped addresses; kept in registers)
            for (int q = 0; q < MP_NX; q++) u[q] = *(device const float4 *)(x + ulong(uint(xo[q] + kl)));
#if MF_FMT == 0
            for (int un = 0; un < MP_NU; un++) wv[un] = *(device const uint2 *)(wp + ulong(uint(kl) >> 1u) + ulong(8 * un));
            sv = scp[gl];
            bv = bip[gl];
            gleft -= 1;
            if (gleft == 0) {
                gl += 1;
                gleft = gsteps;
            }
#elif MF_FMT == 4
            device const uchar *bp = wp + ulong(uint(kl) >> 8u) * 144ul;
            hv = *(device const uint4 *)bp;
            for (int un = 0; un < MP_NU; un++)
                qv[un] = *(device const uint4 *)(bp + 16 + 32 * ((kl >> 6) & 3) + 16 * (hh0 + un));
#elif MF_WPACK
            device const uchar *bp = wp + ulong(uint(kl) >> 8u) * 210ul;
            int i6 = kl & 255;
            int n = i6 >> 7;
            int k = (i6 >> 5) & 3;
            for (int un = 0; un < MP_NU; un++) {
                qlw[un] = wp_load16_a2(bp + ulong(64 * n + 32 * (k & 1) + 16 * (hh0 + un)));
                qhw[un] = wp_load16_a2(bp + ulong(128 + 32 * n + 16 * (hh0 + un)));
            }
            spv = *(device const ushort *)(bp + 192 + 8 * n + 2 * k);
            dv = *(device const ushort *)(bp + 208);
#else
            device const uchar *bp = wp + ulong(uint(kl) >> 8u) * 210ul;
            int i6 = kl & 255;
            int n = i6 >> 7;
            int k = (i6 >> 5) & 3;
            for (int un = 0; un < MP_NU; un++) {
                device const ushort *ql = (device const ushort *)(bp + 64 * n + 32 * (k & 1) + 16 * (hh0 + un));
                device const ushort *qh = (device const ushort *)(bp + 128 + 32 * n + 16 * (hh0 + un));
                for (int e = 0; e < 8; e++) {
                    qlv[8 * un + e] = ql[e];
                    qhv[8 * un + e] = qh[e];
                }
                scv[un] = bp[192 + 8 * n + hh0 + un + 2 * k];
            }
            dv = *(device const ushort *)(bp + 208);
#endif
            kl += 32;
        }
        if (step > 0) {
            // step - 1's products from set (step - 1) % 2
            threadgroup half *ts = tl + ((step - 1) & 1) * MP_STAGE;
            for (int kk = 0; kk < 32; kk += 16) {
                coop_half16x16_a a[MC_CT];
                coop_half16x16_b bm[MP_CR];
                for (int i = 0; i < MC_CT; i++) coop_load(a[i], ts + (st + 16 * i) * MC_LD + kk, MC_LD, 0);
                // the weights' tile holds rows of the matrix, the columns of the product's B: column-major
                for (int j = 0; j < MP_CR; j++) coop_load(bm[j], ts + MP_XS + (sr + 16 * j) * MC_LD + kk, MC_LD, 1);
                for (int i = 0; i < MC_CT; i++)
                    for (int j = 0; j < MP_CR; j++) coop_multiply_accumulate(MC_ACC[i][j], a[i], bm[j], MC_ACC[i][j]);
            }
#if MC_H16
            // step - 1 covered the columns `kl - 64` .. +32 (`kl` already the loads' next step) or, at the end, `kl - 32` ..
            int kd = step <= nst - 1 ? kl - 32 : kl;
            if (kd % MC_H16 == 0 || kd >= kend) {
                for (int i = 0; i < MC_CT; i++)
                    for (int j = 0; j < MP_CR; j++) {
                        coop_add(acc[i][j], hacc[i][j]);
                        hacc[i][j] = coop_half16x16_acc(0.0f);
                    }
            }
#endif
        }
    }
    // the results: each SIMD group moves its accumulators one at a time through 16 x 16 floats (the tiles are halves, and a
    // cooperative matrix is stored only into an array of its own type), each lane writing 8 of them
    // (`MF_EPI`: 1 adds to `out`; 2 takes the gate block j and its up block j + 1 together, as `MF_EPILOGUE`)
    threadgroup float *cw = cs + (int(sg) >> 1) * MP_CW;
    int lane = it & 31;
    bool hb = hasb != 0 && ks == 0;
    for (int round = 0; round < 2; round++) {
        if ((int(sg) & 1) == round) {
            for (int i = 0; i < MC_CT; i++) {
#if MF_EPI == 2
                int h = rows / 2;
                for (int j = 0; j < MP_CR; j += 2) {
                    coop_store(acc[i][j], cw, 16, 0);
                    coop_store(acc[i][j + 1], cw + 256, 16, 0);
                    simdgroup_barrier(mem_flags::mem_threadgroup);
                    for (int e = lane; e < 256; e += 32) {
                        int t = t0 + st + 16 * i + (e >> 4);
                        int jo = ((r0 + sr + 16 * j) >> 1) + (e & 15);
                        if (t < ntok && jo < h) {
                            float gi = cw[e] + (hb ? bias[jo] : 0.0f);
                            float up = cw[256 + e] + (hb ? bias[h + jo] : 0.0f);
                            op[ulong(t) * ulong(ostride) + ulong(jo)] = gi / (1.0f + mf_exp(-gi)) * up;
                        }
                    }
                    simdgroup_barrier(mem_flags::mem_threadgroup);
                }
#else
                for (int j = 0; j < MP_CR; j++) {
                    coop_store(acc[i][j], cw, 16, 0);
                    simdgroup_barrier(mem_flags::mem_threadgroup);
                    for (int e = lane; e < 256; e += 32) {
                        int t = t0 + st + 16 * i + (e >> 4);
                        int r = r0 + sr + 16 * j + (e & 15);
                        if (t < ntok && r < rows) {
                            device float *ep = op + ulong(t) * ulong(ostride) + ulong(obase + r);
                            MF_STORE(ep, cw[e] + (hb ? bias[obase + r] : 0.0f));
                        }
                    }
                    simdgroup_barrier(mem_flags::mem_threadgroup);
                }
#endif
            }
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
    }
}
#endif
#endif

// The product of small batches (std.gpu.55): the same matrix by `MT_NT` tokens (1 to 8, one pipeline each), in the shape of the
// decode step's float product: a SIMD group makes `MT_RPS` rows, a lane takes 16 bytes of each (32 weights, 32 consecutive
// columns), turns their nibbles into numbers once in column order, and multiplies them by the 32 activations of every token,
// so the weights are read and unpacked once for the batch, with no threadgroup memory and no barrier. Buffers and constants
// as `MF_NAME` (`ntok` is `MT_NT`); a threadgroup is `MT_NSG` SIMD groups.
#ifndef MT_NT
#define MT_NT 1
#endif
#ifndef MT_RPS
#define MT_RPS 2
#endif
#ifndef MT_NSG
#define MT_NSG 4
#endif
kernel void gemv_u4t(
    device const uchar *w [[buffer(0)]],
    device const ushort *sc [[buffer(1)]],
    device const ushort *bi [[buffer(2)]],
    device const float *x [[buffer(3)]],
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
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    int row0 = (int(tg) * MT_NSG + int(sg)) * MT_RPS;
    if (row0 >= rows) return;
    int groups = cols / group;
    int rb = cols / 2;
    int cpg = group / 32;
    int nchunk = cols / 32;
    float part[MT_NT][MT_RPS];
    for (int t = 0; t < MT_NT; t++)
        for (int r = 0; r < MT_RPS; r++) part[t][r] = 0.0f;
    for (int c = int(lane); c < nchunk; c += 32) {
        int g = c / cpg;
        // the 32 nibbles of each row in column order: byte j holds column 2j (low nibble) and 2j + 1 (high)
        float4 q[MT_RPS][8];
        float s[MT_RPS], b[MT_RPS];
        for (int r = 0; r < MT_RPS; r++) {
            int row = row0 + r < rows ? row0 + r : rows - 1;
            uint4 v = *(device const uint4 *)(w + ulong(row) * ulong(rb) + ulong(16 * c));
            for (int k = 0; k < 4; k++) {
                uchar4 by = as_type<uchar4>(v[k]);
                float4 lo = float4(by & uchar4(15));
                float4 hi = float4(by >> uchar4(4));
                q[r][2 * k] = float4(lo.x, hi.x, lo.y, hi.y);
                q[r][2 * k + 1] = float4(lo.z, hi.z, lo.w, hi.w);
            }
            s[r] = mf_scale(sc[row * groups + g], sfmt);
            b[r] = mf_scale(bi[row * groups + g], sfmt);
        }
        for (int t = 0; t < MT_NT; t++) {
            device const float4 *xp = (device const float4 *)(x + ulong(t) * ulong(cols) + ulong(32 * c));
            float4 xs[8];
            float4 sx4 = float4(0.0f);
            for (int k = 0; k < 8; k++) {
                xs[k] = xp[k];
                sx4 += xs[k];
            }
            float sumx = (sx4.x + sx4.y) + (sx4.z + sx4.w);
            for (int r = 0; r < MT_RPS; r++) {
                float4 a = q[r][0] * xs[0];
                for (int k = 1; k < 8; k++) a = fma(q[r][k], xs[k], a);
                float d = (a.x + a.y) + (a.z + a.w);
                part[t][r] = fma(s[r], d, fma(b[r], sumx, part[t][r]));
            }
        }
    }
    for (int t = 0; t < MT_NT; t++) {
        for (int r = 0; r < MT_RPS; r++) {
            float sum = simd_sum(part[t][r]);
            int row = row0 + r;
            if (lane == 0 && row < rows)
                out[ulong(t) * ulong(ostride) + ulong(obase + row)] = sum + (hasb != 0 ? bias[obase + row] : 0.0f);
        }
    }
}
