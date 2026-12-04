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
#define MF_SGR (MF_BR / (8 * (4 / MF_NT)))
#define MF_LD (MF_BK + 8)
// threads a row and bytes of weights a thread loads each step
#define MF_TPR (128 / MF_BR)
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

// The 16 weights of columns `k0 + 16 hh ..` of the row at `rp` (its first byte) in a K format, into `v`.
static inline void mf_kweights(device const uchar *rp, int k0, int hh, thread float *v) {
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
    int r0 = (int(tg) % nrt) * MF_BR;
    int t0 = (int(tg) / nrt) * MF_BT;
    int groups = cols / group;
    int rb = cols / 2;
    // this thread's loads: weights of row `lr`, bytes `lb ..` +8 of the step; activations as float4s `e`, `e + 128`, ...
    int lr = int(tid) / MF_TPR;
    int lb = (int(tid) % MF_TPR) * MF_WB;
    bool row_in = r0 + lr < rows;
    int row = row_in ? r0 + lr : rows - 1;
#if MF_FMT == 0
    device const uchar *wp = w + ulong(row) * ulong(rb) + ulong(lb);
#else
    device const uchar *wp = w + ulong(row) * ulong(cols / 256 * (MF_FMT == 4 ? 144 : 210));
#endif
    int st = int(sg) % MF_NT * (8 * MF_SGT);
    int sr = int(sg) / MF_NT * (8 * MF_SGR);
    simdgroup_float8x8 acc[MF_SGT][MF_SGR];
    for (int i = 0; i < MF_SGT; i++)
        for (int j = 0; j < MF_SGR; j++) acc[i][j] = simdgroup_float8x8(0.0f);
    for (int k0 = 0; k0 < cols; k0 += MF_BK) {
        float4 u[(MF_BT * MF_BK / 4 + 127) / 128];
        for (int q = 0; q < (MF_BT * MF_BK / 4 + 127) / 128; q++) {
            int e = int(tid) + 128 * q;
            int t = t0 + e / (MF_BK / 4);
            u[q] = e < MF_BT * MF_BK / 4 && t < ntok ? *(device const float4 *)(x + ulong(t) * ulong(cols) + ulong(k0 + e % (MF_BK / 4) * 4)) : float4(0.0f);
        }
#if MF_FMT == 0
        uint wv[MF_WB / 4];
        for (int k = 0; k < MF_WB / 4; k++) wv[k] = ((device const uint *)(wp + k0 / 2))[k];
        int g = (k0 + 2 * lb) / group;
        float s = row_in ? mf_scale(sc[row * groups + g], sfmt) : 0.0f;
        float b = row_in ? mf_scale(bi[row * groups + g], sfmt) : 0.0f;
#else
        float kv[16];
        mf_kweights(wp, k0, int(tid) % 2, kv);
        if (!row_in)
            for (int e = 0; e < 16; e++) kv[e] = 0.0f;
#endif
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (int q = 0; q < (MF_BT * MF_BK / 4 + 127) / 128; q++) {
            int e = int(tid) + 128 * q;
            if (e < MF_BT * MF_BK / 4) *(threadgroup MF_XT4 *)(xs + e / (MF_BK / 4) * MF_LD + e % (MF_BK / 4) * 4) = MF_XT4(u[q]);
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
    for (int e = int(tid); e < MF_BT * MF_BR; e += 128) {
        int t = t0 + e / MF_BR;
        int r = r0 + e % MF_BR;
        if (t < ntok && r < rows)
            out[ulong(t) * ulong(ostride) + ulong(obase + r)] = cs[e] + (hasb != 0 ? bias[obase + r] : 0.0f);
    }
}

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

// The product of a few tokens with no barrier between SIMD groups (issue 2144): each SIMD group makes `MS_RT` rows (16 or 32) of
// up to 8 tokens alone. A step of `MS_BK` columns (32 or 64): its lanes dequantise the rows' weights (a lane a part of a row, 8 or
// 16 bytes) and load the tokens' activations into the SIMD group's own slice of threadgroup memory, then multiply 8 x 8 blocks with
// SIMD-group matrices; only `simdgroup_barrier` orders a slice. Buffers and constants as `MF_NAME` (`ntok` at most 8); a
// threadgroup is 4 SIMD groups.
#ifndef MS_RT
#define MS_RT 16
#endif
#ifndef MS_BK
#define MS_BK 32
#endif
#define MS_LD (MS_BK + 8)
// lanes a row and bytes a lane loads each step
#define MS_LPR (32 / MS_RT)
#define MS_WB (MS_BK / 2 / MS_LPR)
kernel void gemm_u4sg(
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
    threadgroup half wsm[4][MS_RT * MS_LD];
    threadgroup float xsm[4][8 * MS_LD];
    threadgroup float csm[4][8 * MS_RT];
    threadgroup half *ws = wsm[sg];
    threadgroup float *xs = xsm[sg];
    int r0 = (int(tg) * 4 + int(sg)) * MS_RT;
    if (r0 >= rows) return;
    int groups = cols / group;
    int rb = cols / 2;
    int lr = int(lane) / MS_LPR;
    int lb = (int(lane) % MS_LPR) * MS_WB;
    bool row_in = r0 + lr < rows;
    int row = row_in ? r0 + lr : rows - 1;
    device const uchar *wp = w + ulong(row) * ulong(rb) + ulong(lb);
    // activations: token `lane / 4`, columns `(lane % 4) * MS_BK / 4 ..` of the step
    int xt = int(lane) / 4;
    int xc = (int(lane) % 4) * (MS_BK / 4);
    bool tok_in = xt < ntok;
    device const float *xp = x + ulong(tok_in ? xt : 0) * ulong(cols) + ulong(xc);
    simdgroup_float8x8 acc[MS_RT / 8];
    for (int j = 0; j < MS_RT / 8; j++) acc[j] = simdgroup_float8x8(0.0f);
    for (int k0 = 0; k0 < cols; k0 += MS_BK) {
        uint wv[MS_WB / 4];
        for (int k = 0; k < MS_WB / 4; k++) wv[k] = ((device const uint *)(wp + k0 / 2))[k];
        float4 xv[MS_BK / 16];
        for (int k = 0; k < MS_BK / 16; k++) xv[k] = tok_in ? ((device const float4 *)(xp + k0))[k] : float4(0.0f);
        int g = (k0 + 2 * lb) / group;
        float s = row_in ? mf_scale(sc[row * groups + g], sfmt) : 0.0f;
        float b = row_in ? mf_scale(bi[row * groups + g], sfmt) : 0.0f;
        simdgroup_barrier(mem_flags::mem_threadgroup);
        threadgroup half *wr = ws + lr * MS_LD + 2 * lb;
        for (int k = 0; k < MS_WB / 4; k++) {
            uint wd = wv[k];
            for (int j = 0; j < 4; j++) {
                uint byte = (wd >> (8 * j)) & 0xFFu;
                wr[8 * k + 2 * j] = half(fma(s, float(byte & 15u), b));
                wr[8 * k + 2 * j + 1] = half(fma(s, float(byte >> 4), b));
            }
        }
        for (int k = 0; k < MS_BK / 16; k++) *(threadgroup float4 *)(xs + xt * MS_LD + xc + 4 * k) = xv[k];
        simdgroup_barrier(mem_flags::mem_threadgroup);
        for (int kk = 0; kk < MS_BK; kk += 8) {
            simdgroup_float8x8 a;
            simdgroup_load(a, xs + kk, MS_LD);
            for (int j = 0; j < MS_RT / 8; j++) {
                simdgroup_half8x8 bm;
                simdgroup_load(bm, ws + 8 * j * MS_LD + kk, MS_LD, ulong2(0, 0), true);
                simdgroup_multiply_accumulate(acc[j], a, bm, acc[j]);
            }
        }
    }
    threadgroup float *cs = csm[sg];
    for (int j = 0; j < MS_RT / 8; j++) simdgroup_store(acc[j], cs + 8 * j, MS_RT);
    simdgroup_barrier(mem_flags::mem_threadgroup);
    for (int e = int(lane); e < 8 * MS_RT; e += 32) {
        int t = e / MS_RT;
        int r = r0 + e % MS_RT;
        if (t < ntok && r < rows)
            out[ulong(t) * ulong(ostride) + ulong(obase + r)] = cs[e] + (hasb != 0 ? bias[obase + r] : 0.0f);
    }
}
