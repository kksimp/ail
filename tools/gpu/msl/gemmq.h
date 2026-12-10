// The int8 batched product of prefill on CUDA's tensor cores (std.gpu.55 and std.gpu.61, kksimp/ail#2508): the shape of
// llama.cpp's MMQ (MIT; an algorithm port, the code is new). `mmq_quant` rounds the activations to 8-bit integers once a
// product, and `gemm_q8` multiplies them by a GGUF K-quant matrix whose weights it unpacks to 8-bit integers in threadgroup
// memory, with the 8-bit cooperative matrices of std.gpu.61 (`mma.sync` m16n8k32 / m16n8k16 of signed bytes, 32-bit sums),
// the scales applied to the sums of each block of 256 columns. Never built for Metal or Vulkan (`AIL.coop.1`).
#include <metal_stdlib>
using namespace metal;

// `mmq_quant`: token `t` of the `ntok` tokens of `x` (f32, token-major, `cols` a multiple of 256) as `q[t * cols + c]`, an 8-bit
// integer, x ~ q * d * e: `d[t * (cols / 256) + b]` is the scale of its block `b` of 256 (the largest magnitude M / (127 * 8))
// and `e[t * (cols / 32) + j]` that of its 32 columns `32 j ..` (8, 4, 2 or 1: the smallest with its own largest magnitude
// m * 127 * 8 / e at most M * 127, so a block of small numbers keeps up to 3 more bits), q rounded to nearest; `s[t * (cols /
// 32) + j]` is the exact sum of x over those 32 columns (for the K-quant minimums). One SIMD group a block of 256 of a token,
// 8 numbers a lane; `n` = 32 * ntok * cols / 256.
kernel void mmq_quant(
    device const float *x [[buffer(0)]],
    device uint *q [[buffer(1)]],
    device float *d [[buffer(2)]],
    device float *s [[buffer(3)]],
    device int *e [[buffer(4)]],
    constant int &cols [[buffer(5)]],
    constant int &ntok [[buffer(6)]],
    uint gid [[thread_position_in_grid]],
    uint lane [[thread_index_in_simdgroup]]) {
    int nb = cols / 256;
    int wi = int(gid) / 32;
    int t = wi / nb;
    int b = wi % nb;
    if (t >= ntok) return;
    ulong at = ulong(t) * ulong(cols) + ulong(256 * b + 8 * int(lane));
    float4 v0 = *(device const float4 *)(x + at);
    float4 v1 = *(device const float4 *)(x + at + 4);
    float4 a = fmax(fabs(v0), fabs(v1));
    float m8 = fmax(fmax(a.x, a.y), fmax(a.z, a.w));
    float m32 = fmax(m8, simd_shuffle_xor(m8, 1));
    m32 = fmax(m32, simd_shuffle_xor(m32, 2));
    float m = simd_max(m8);
    // the 32 columns' scale: 1 (whole steps of M / 127) unless their largest magnitude is at most M / 2, M / 4, M / 8
    int ex = 8;
    if (m32 * 2.0f <= m) ex = 4;
    if (m32 * 4.0f <= m) ex = 2;
    if (m32 * 8.0f <= m) ex = 1;
    float sc = m / 1016.0f;
    float id = m > 0.0f ? 1016.0f / (m * float(ex)) : 0.0f;
    int4 q0 = clamp(int4(rint(v0 * id)), int4(-127), int4(127));
    int4 q1 = clamp(int4(rint(v1 * id)), int4(-127), int4(127));
    uint w0 = (uint(q0.x) & 255u) | ((uint(q0.y) & 255u) << 8) | ((uint(q0.z) & 255u) << 16) | ((uint(q0.w) & 255u) << 24);
    uint w1 = (uint(q1.x) & 255u) | ((uint(q1.y) & 255u) << 8) | ((uint(q1.z) & 255u) << 16) | ((uint(q1.w) & 255u) << 24);
    q[at / 4] = w0;
    q[at / 4 + 1] = w1;
    float sum = (v0.x + v0.y) + (v0.z + v0.w) + ((v1.x + v1.y) + (v1.z + v1.w));
    sum += simd_shuffle_xor(sum, 1);
    sum += simd_shuffle_xor(sum, 2);
    if (lane % 4 == 0) {
        s[ulong(t) * ulong(cols / 32) + ulong(8 * b + int(lane) / 4)] = sum;
        e[ulong(t) * ulong(cols / 32) + ulong(8 * b + int(lane) / 4)] = ex;
    }
    if (lane == 0) d[t * nb + b] = sc;
}

// `gemm_q8`: `out[t * ostride + obase + r]` = row `r` of the `rows` rows of a K-quant matrix (`MQ_FMT` 4 Q4_K, 6 Q6_K; the
// blocks of `gemm_c16`) by token `t` of `ntok` tokens quantised by `mmq_quant`, plus `bias[obase + r]` where `hasb`.
// Tile: `MQ_BT` tokens (32 or 64) by 64 rows, 128 threads; SIMD group s makes the tokens `MQ_BT / 2 * (s % 2)` .. and rows
// 32 * (s / 2) .. +32. A step is 64 columns: the activations (bytes) and the weights unpacked to signed bytes (Q4_K: q 0..15;
// Q6_K: q - 32) go to threadgroup memory as rows of 80 bytes; each sub-block's product (32 columns for Q4_K, 16 for Q6_K) is
// one 8-bit cooperative product, its sums times the sub-block's integer scale added to the block's integer sums `ji`; at the
// end of each block of 256 those times d_x(token) * d(row) go to the float sums, and for Q4_K each sub-block adds
// -dmin * m(row) * sum of x(token) (the exact sum). The integer sums of a block are at most 8 * 2^24 (Q4_K: 32 x 127 x 15 x
// 63 x 8 x 8) and 2^31 (Q6_K: 16 x 127 x 32 x 128 x 8 x 16), so they never wrap. Buffers: 0 weights, 1 q, 2 d, 3 s, 4 e (of
// `mmq_quant`), 5 bias, 6 out. Constants: 7 rows, 8 cols, 9 ntok, 10 hasb, 11 ostride, 12 obase.
#ifndef MQ_FMT
#define MQ_FMT 4
#endif
#ifndef MQ_BT
#define MQ_BT 64
#endif
#define MQ_CT (MQ_BT / 32)
// row stride of the byte tiles, in 32-bit words (80 bytes: 16-byte aligned rows, 8 rows on distinct banks)
#define MQ_LD 20
#if MQ_FMT == 4
#define MQ_NS 2
#else
#define MQ_NS 4
#endif

// Bytes `4 i ..` +4 of `p` as a 32-bit word, from the aligned words `u` (`u[0]` the one holding `p`'s first byte) and the
// misalignment `sh` (0 or 16 bits: Q6_K blocks are 210 bytes, so rows and blocks are 2-byte aligned).
static inline uint mq_word(thread const uint *u, int i, uint sh) {
    return sh == 0u ? u[i] : (u[i] >> 16) | (u[i + 1] << 16);
}

kernel void gemm_q8(
    device const uchar *w [[buffer(0)]],
    device const uint *xq [[buffer(1)]],
    device const float *xd [[buffer(2)]],
    device const float *xsum [[buffer(3)]],
    device const int *xe [[buffer(4)]],
    device const float *bias [[buffer(5)]],
    device float *out [[buffer(6)]],
    constant int &rows [[buffer(7)]],
    constant int &cols [[buffer(8)]],
    constant int &ntok [[buffer(9)]],
    constant int &hasb [[buffer(10)]],
    constant int &ostride [[buffer(11)]],
    constant int &obase [[buffer(12)]],
    uint tg [[threadgroup_position_in_grid]],
    uint tid [[thread_index_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]]) {
    threadgroup uint xs[MQ_BT * MQ_LD];
    threadgroup uint ws[64 * MQ_LD];
    // the tokens' d_x of the block, minus the sums of x and the scales e of a step's blocks of 32; the rows' d, integer
    // scales of the step's sub-blocks and dmin * m (Q4_K)
    threadgroup float tdx[MQ_BT];
    threadgroup float tsx[2 * MQ_BT];
    threadgroup int tex[2 * MQ_BT];
    threadgroup float rd[64];
    threadgroup int rsc[MQ_NS * 64];
    threadgroup float rmn[2 * 64];
    threadgroup float cs[MQ_BT * 64];
    uint nrt = uint(rows + 63) >> 6;
    int r0 = int(tg % nrt) * 64;
    int t0 = int(tg / nrt) * MQ_BT;
    uint ut = tid;
    // this thread's weights: half `hh` of row `lr`
    int lr = int(ut >> 1);
    int hh = int(ut & 1u);
    bool row_in = r0 + lr < rows;
    int row = row_in ? r0 + lr : rows - 1;
    device const uchar *wp = w + ulong(row) * ulong((cols >> 8) * (MQ_FMT == 4 ? 144 : 210));
    // this thread's activations: words `4 (e % 4)` .. +4 of token `t0 + e / 4` for e = tid + 128 q, and its slots in `xs`
    device const uint *xp[MQ_BT / 32];
    bool xin[MQ_BT / 32];
    int xat[MQ_BT / 32];
    for (int q = 0; q < MQ_BT / 32; q++) {
        int e = int(ut) + 128 * q;
        int t = t0 + (e >> 2);
        xin[q] = t < ntok;
        xp[q] = xq + ulong(xin[q] ? t : 0) * ulong(cols >> 2) + ulong(4 * (e & 3));
        xat[q] = (e >> 2) * MQ_LD + 4 * (e & 3);
    }
    // the token whose scales this thread loads (the first `MQ_BT` threads)
    bool tin = int(ut) < MQ_BT && t0 + int(ut) < ntok;
    ulong tj = ulong(tin ? t0 + int(ut) : 0) * ulong(cols >> 5);
    ulong tb = ulong(tin ? t0 + int(ut) : 0) * ulong(cols >> 8);
    int st = int(sg & 1u) * (MQ_BT / 2);
    int sr = int(sg >> 1) * 32;
    coop_float16x16_acc acc[MQ_CT][2];
    coop_int16x16_acc ji[MQ_CT][2];
    for (int i = 0; i < MQ_CT; i++)
        for (int j = 0; j < 2; j++) {
            acc[i][j] = coop_float16x16_acc(0.0f);
            ji[i][j] = coop_int16x16_acc(0);
        }
    for (int k0 = 0; k0 < cols; k0 += 64) {
        int blk = k0 >> 8;
        int sub = (k0 >> 6) & 3;
        uint4 u[MQ_BT / 32];
        for (int q = 0; q < MQ_BT / 32; q++) u[q] = xin[q] ? *(device const uint4 *)(xp[q] + (k0 >> 2)) : uint4(0u);
        float tdv = 0.0f;
        float tsv0 = 0.0f;
        float tsv1 = 0.0f;
        int tev0 = 0;
        int tev1 = 0;
        if (tin) {
            ulong j0 = tj + ulong(k0 >> 5);
            tdv = xd[tb + ulong(blk)];
            tsv0 = -xsum[j0];
            tsv1 = -xsum[j0 + 1ul];
            tev0 = xe[j0];
            tev1 = xe[j0 + 1ul];
        }
        // the weights: 32 bytes of the row, as 8 words (Q4_K: words 0..3 of sub-block 2 sub, 4..7 of 2 sub + 1, columns 16 hh ..)
        uint wv[8];
        float dr;
        int sc0;
        int sc1;
        float mn = 0.0f;
#if MQ_FMT == 4
        device const uchar *bp = wp + ulong(blk) * 144ul;
        uint4 hv = *(device const uint4 *)bp;
        uint4 qv = *(device const uint4 *)(bp + 16 + 32 * sub + 16 * hh);
        for (int e = 0; e < 4; e++) {
            wv[e] = qv[e] & 0x0F0F0F0Fu;
            wv[4 + e] = (qv[e] >> 4) & 0x0F0F0F0Fu;
        }
        // sub-block j = 2 sub + hh: its 6-bit scale and minimum (ggml's get_scale_min_k4)
        int j = 2 * sub + hh;
        uint k = uint(j & 3) * 8u;
        uint sj, mj;
        if (j < 4) {
            sj = (hv.y >> k) & 63u;
            mj = (hv.z >> k) & 63u;
        } else {
            sj = ((hv.w >> k) & 15u) | (((hv.y >> (k + 6u)) & 3u) << 4);
            mj = ((hv.w >> (k + 4u)) & 15u) | (((hv.z >> (k + 6u)) & 3u) << 4);
        }
        dr = float(as_type<half>(ushort(hv.x & 0xFFFFu)));
        sc0 = int(sj);
        sc1 = 0;
        mn = float(as_type<half>(ushort(hv.x >> 16))) * float(mj);
#else
        // columns 64 sub + 32 hh + l (l 0..31): half n = sub / 2, k = 2 (sub % 2) + hh; the block from an aligned word
        device const uchar *bp = wp + ulong(blk) * 210ul;
        uint sh = uint(ulong(bp) & 3ul) * 8u;
        device const uint *bw = (device const uint *)(bp - int(sh >> 3));
        int n = sub >> 1;
        uint ns = 4u * uint(sub & 1);
        uint ql[9];
        uint qh[9];
        for (int e = 0; e < 9; e++) {
            ql[e] = bw[16 * n + 8 * hh + e];
            qh[e] = bw[32 + 8 * n + e];
        }
        for (int e = 0; e < 8; e++) {
            uint v = ((mq_word(ql, e, sh) >> ns) & 0x0F0F0F0Fu) | (((mq_word(qh, e, sh) >> (ns + 2u * uint(hh))) & 0x03030303u) << 4);
            // q - 32 in each byte, with no borrow between them
            wv[e] = ((v | 0x80808080u) - 0x20202020u) ^ 0x80808080u;
        }
        // (the word after is read only when misaligned: the block's last bytes are its scales and d)
        uint sw2[2];
        sw2[0] = bw[48 + 2 * n + (sub & 1)];
        sw2[1] = sh != 0u ? bw[49 + 2 * n + (sub & 1)] : 0u;
        uint sw = mq_word(sw2, 0, sh);
        dr = float(as_type<half>(*(device const ushort *)(bp + 208)));
        // the scales of the 16-column groups 2 hh and 2 hh + 1 of the step: bytes 2 hh, 2 hh + 1 of `sw`
        sc0 = int(as_type<char>(uchar((sw >> (16u * uint(hh))) & 255u)));
        sc1 = int(as_type<char>(uchar((sw >> (16u * uint(hh) + 8u)) & 255u)));
#endif
        if (!row_in) {
            for (int e = 0; e < 8; e++) wv[e] = 0u;
            dr = 0.0f;
            sc0 = 0;
            sc1 = 0;
            mn = 0.0f;
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (int q = 0; q < MQ_BT / 32; q++) {
            xs[xat[q]] = u[q].x;
            xs[xat[q] + 1] = u[q].y;
            xs[xat[q] + 2] = u[q].z;
            xs[xat[q] + 3] = u[q].w;
        }
#if MQ_FMT == 4
        for (int e = 0; e < 4; e++) {
            ws[lr * MQ_LD + 4 * hh + e] = wv[e];
            ws[lr * MQ_LD + 8 + 4 * hh + e] = wv[4 + e];
        }
        rsc[hh * 64 + lr] = sc0;
        rmn[hh * 64 + lr] = mn;
#else
        for (int e = 0; e < 8; e++) ws[lr * MQ_LD + 8 * hh + e] = wv[e];
        rsc[(2 * hh) * 64 + lr] = sc0;
        rsc[(2 * hh + 1) * 64 + lr] = sc1;
#endif
        if (hh == 0) rd[lr] = dr;
        if (int(ut) < MQ_BT) {
            if (sub == 0) tdx[ut] = tdv;
            tsx[ut] = tsv0;
            tsx[MQ_BT + int(ut)] = tsv1;
            tex[ut] = tev0;
            tex[MQ_BT + int(ut)] = tev1;
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
#if MQ_FMT == 4
        for (int c = 0; c < 2; c++) {
            coop_char16x32_a a[MQ_CT];
            coop_char32x16_b b[2];
            for (int i = 0; i < MQ_CT; i++) coop_load(a[i], xs + (st + 16 * i) * MQ_LD + 8 * c, MQ_LD, 0);
            for (int j = 0; j < 2; j++) coop_load(b[j], ws + (sr + 16 * j) * MQ_LD + 8 * c, MQ_LD, 1);
            for (int i = 0; i < MQ_CT; i++)
                for (int j = 0; j < 2; j++) {
                    coop_int16x16_acc p = coop_int16x16_acc(0);
                    coop_multiply_accumulate(p, a[i], b[j], p);
                    coop_int_scale_accumulate(ji[i][j], p, tex + c * MQ_BT + st + 16 * i, rsc + c * 64 + sr + 16 * j);
                    coop_outer_accumulate(acc[i][j], tsx + c * MQ_BT + st + 16 * i, rmn + c * 64 + sr + 16 * j);
                }
        }
#else
        for (int c = 0; c < 4; c++) {
            coop_char16x16_a a[MQ_CT];
            coop_char16x16_b b[2];
            for (int i = 0; i < MQ_CT; i++) coop_load(a[i], xs + (st + 16 * i) * MQ_LD + 4 * c, MQ_LD, 0);
            for (int j = 0; j < 2; j++) coop_load(b[j], ws + (sr + 16 * j) * MQ_LD + 4 * c, MQ_LD, 1);
            for (int i = 0; i < MQ_CT; i++)
                for (int j = 0; j < 2; j++) {
                    coop_int16x16_acc p = coop_int16x16_acc(0);
                    coop_multiply_accumulate(p, a[i], b[j], p);
                    coop_int_scale_accumulate(ji[i][j], p, tex + c / 2 * MQ_BT + st + 16 * i, rsc + c * 64 + sr + 16 * j);
                }
        }
#endif
        if (sub == 3) {
            for (int i = 0; i < MQ_CT; i++)
                for (int j = 0; j < 2; j++) {
                    coop_scale_accumulate(acc[i][j], ji[i][j], tdx + st + 16 * i, rd + sr + 16 * j);
                    ji[i][j] = coop_int16x16_acc(0);
                }
        }
    }
    for (int i = 0; i < MQ_CT; i++)
        for (int j = 0; j < 2; j++) coop_store(acc[i][j], cs + (st + 16 * i) * 64 + sr + 16 * j, 64, 0);
    threadgroup_barrier(mem_flags::mem_threadgroup);
    for (int e = int(ut); e < MQ_BT * 64; e += 128) {
        int t = t0 + (e >> 6);
        int r = r0 + (e & 63);
        if (t < ntok && r < rows)
            out[ulong(t) * ulong(ostride) + ulong(obase + r)] = cs[e] + (hasb != 0 ? bias[obase + r] : 0.0f);
    }
}
