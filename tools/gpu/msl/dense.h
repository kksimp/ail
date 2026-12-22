// std.gpu.68 (std.gpu.dense): products over weights stored as f16 or bf16, an erf GELU and one head's attention weights.
// std/gpu/dense.ail holds it as DENSE_MSL (tools/gpu/gen_dense_msl.py). Tested as C++ by tools/gpu/test_dense.sh.
//
// `dense_gemm`: `rows` rows of `cols` 16-bit numbers by `ntok` tokens of `cols` f32 numbers. A threadgroup of 128 threads
// (4 SIMD groups) makes a tile of DN_BM tokens by DN_BN rows, 32 columns a step through threadgroup memory: the shape of
// `gemm_mx` (gemmx.h), whose tile order and element-by-element fragment loads are MLX's (see its notice). SIMD group s
// starts at token 8 (s / DN_WN) and row 8 (s % DN_WN); its 8 x 8 accumulators are 8 DN_WM tokens and 8 DN_WN rows apart.
// The includer defines:
//   DN_BF16 1: the weights are bf16 (f16 otherwise); widened exactly unless DN_HALF
//   DN_HALF 1: both tiles in half precision (activations rounded, bf16 weights rounded, f16 weights exact), summed in f32
//   DN_GELU 1: the epilogue is gelu(sum + bias), the erf form
//   DN_BM, DN_BN, DN_WM: 32 64 2, or 8 128 1 for a few tokens
//   DN_SG 1: fragments moved with `simdgroup_load` and `simdgroup_store` only, the subset std.gpu.msl translates (std.gpu.61);
//     0 (Metal): element loads and stores through `thread_elements`
#include <metal_stdlib>
#include <metal_simdgroup_matrix>
using namespace metal;

#ifndef DN_BF16
#define DN_BF16 0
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
#define DN_WN (4 / DN_WM)
// accumulators a SIMD group along the tokens and the rows
#define DN_TM (DN_BM / (8 * DN_WM))
#define DN_TN (DN_BN / (8 * DN_WN))
// numbers a row of a tile: 32 columns and 8 unused
#define DN_LD 40
// vectors of four numbers a thread loads a step: activations (rounded up) and weights
#define DN_NX ((DN_BM * 8 + 127) / 128)
#define DN_NW (DN_BN * 8 / 128)
#if DN_HALF
#define DN_XT half
#define DN_XT4 half4
#else
#define DN_XT float
#define DN_XT4 float4
#endif
// the weights' tile: half where that is exact and the fragments are widened as they are loaded, or in half precision
#if DN_HALF || (!DN_BF16 && !DN_SG)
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
#define DN_XOFF ((DN_BM * DN_LD * sizeof(DN_XT) + 15) / 16 * 4)
#define DN_TILES (DN_XOFF + (DN_BN * DN_LD * sizeof(DN_WT) + 3) / 4)
#define DN_SMEM (DN_TILES > DN_BM * DN_BN ? DN_TILES : DN_BM * DN_BN)
#define DN_UNROLL _Pragma("clang loop unroll(full)")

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

// Buffers: 0 weights, 1 x, 2 bias, 3 out. Row `r` of token `t` goes to `out[t * ostride + obase + r]`; the weights start at
// 16-bit number `wat` of their buffer; `bias[r]` is added where `hasb`.
kernel void dense_gemm(
    device const ushort *w [[buffer(0)]],
    device const float *x [[buffer(1)]],
    device const float *bias [[buffer(2)]],
    device float *out [[buffer(3)]],
    constant int &rows [[buffer(4)]],
    constant int &cols [[buffer(5)]],
    constant int &ntok [[buffer(6)]],
    constant int &wat [[buffer(7)]],
    constant int &hasb [[buffer(8)]],
    constant int &ostride [[buffer(9)]],
    constant int &obase [[buffer(10)]],
    uint tg [[threadgroup_position_in_grid]],
    uint tid [[thread_index_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    threadgroup float smem[DN_SMEM];
    threadgroup DN_XT *xs = (threadgroup DN_XT *)smem;
    threadgroup DN_WT *ws = (threadgroup DN_WT *)(smem + DN_XOFF);
    int nrt = (rows + DN_BN - 1) / DN_BN;
    int r0 = (int(tg) % nrt) * DN_BN;
    int t0 = (int(tg) / nrt) * DN_BM;
    int tm = 8 * (int(sg) / DN_WN);
    int tn = 8 * (int(sg) % DN_WN);
    simdgroup_float8x8 acc[DN_TM][DN_TN];
    for (int i = 0; i < DN_TM; i++)
        for (int j = 0; j < DN_TN; j++) acc[i][j] = simdgroup_float8x8(0.0f);
#if !DN_SG
    // this lane's two numbers of an 8 x 8 fragment: row `fm`, columns `fn` and `fn + 1`
    int qid = int(lane) / 4;
    int fm = (qid & 4) + (int(lane) / 2) % 4;
    int fn = (qid & 2) * 2 + (int(lane) % 2) * 2;
#endif
    for (int k0 = 0; k0 < cols; k0 += 32) {
        // the step's loads into registers, so that they run beside the last step's products
        float4 u[DN_NX];
        float4 v[DN_NW];
        for (int q = 0; q < DN_NX; q++) {
            int e = int(tid) + 128 * q;
            int t = t0 + e / 8;
            int k = k0 + e % 8 * 4;
            u[q] = float4(0.0f);
            if (e < DN_BM * 8 && t < ntok) u[q] = dn_x(x + long(t) * long(cols) + long(k), cols - k);
        }
        for (int q = 0; q < DN_NW; q++) {
            int e = int(tid) * DN_NW + q;
            int r = r0 + e / 8;
            int k = k0 + e % 8 * 4;
            v[q] = float4(0.0f);
            if (r < rows) v[q] = dn_w(w + long(wat) + long(r) * long(cols) + long(k), cols - k);
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (int q = 0; q < DN_NX; q++) {
            int e = int(tid) + 128 * q;
            if (e < DN_BM * 8) *(threadgroup DN_XT4 *)(xs + e / 8 * DN_LD + e % 8 * 4) = DN_XT4(u[q]);
        }
        for (int q = 0; q < DN_NW; q++) {
            int e = int(tid) * DN_NW + q;
            *(threadgroup DN_WT4 *)(ws + e / 8 * DN_LD + e % 8 * 4) = DN_WT4(v[q]);
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (int kk = 0; kk < 32; kk += 8) {
            DN_FM a[DN_TM];
            DN_FM bm[DN_TN];
#if DN_SG
            for (int i = 0; i < DN_TM; i++) simdgroup_load(a[i], xs + (tm + 8 * DN_WM * i) * DN_LD + kk, DN_LD);
            for (int j = 0; j < DN_TN; j++) simdgroup_load(bm[j], ws + (tn + 8 * DN_WN * j) * DN_LD + kk, DN_LD, ulong2(0, 0), true);
#else
            simdgroup_barrier(mem_flags::mem_none);
            for (int i = 0; i < DN_TM; i++) {
                threadgroup const DN_XT *ap = xs + (tm + 8 * DN_WM * i + fm) * DN_LD + kk + fn;
                reinterpret_cast<thread float2 &>(a[i].thread_elements()) = float2(float(ap[0]), float(ap[1]));
            }
            simdgroup_barrier(mem_flags::mem_none);
            // element (fm, fn + e) of the transposed weights is row `fn + e`, column `fm` of the tile
            for (int j = 0; j < DN_TN; j++) {
                threadgroup const DN_WT *bp = ws + (tn + 8 * DN_WN * j + fn) * DN_LD + kk + fm;
                reinterpret_cast<thread float2 &>(bm[j].thread_elements()) = float2(float(bp[0]), float(bp[DN_LD]));
            }
            simdgroup_barrier(mem_flags::mem_none);
#endif
            for (int i = 0; i < DN_TM; i++)
                for (int j = 0; j < DN_TN; j++) simdgroup_multiply_accumulate(acc[i][j], a[i], bm[j], acc[i][j]);
        }
    }
#if DN_SG
    threadgroup_barrier(mem_flags::mem_threadgroup);
    for (int i = 0; i < DN_TM; i++)
        for (int j = 0; j < DN_TN; j++)
            simdgroup_store(acc[i][j], smem + (tm + 8 * DN_WM * i) * DN_BN + tn + 8 * DN_WN * j, DN_BN);
    threadgroup_barrier(mem_flags::mem_threadgroup);
    for (int e = int(tid); e < DN_BM * DN_BN; e += 128) {
        int t = t0 + e / DN_BN;
        int r = r0 + e % DN_BN;
        if (t < ntok && r < rows) {
            float s = smem[e];
            if (hasb != 0) s = s + bias[r];
#if DN_GELU
            s = dn_gelu(s);
#endif
            out[long(t) * long(ostride) + long(obase + r)] = s;
        }
    }
#else
    // unrolled in full, so `acc` is never indexed by a variable (see gemmx.h)
    DN_UNROLL
    for (int i = 0; i < DN_TM; i++) {
        int t = t0 + tm + 8 * DN_WM * i + fm;
        if (t >= ntok) continue;
        device float *op = out + long(t) * long(ostride) + long(obase);
        DN_UNROLL
        for (int j = 0; j < DN_TN; j++) {
            int r = r0 + tn + 8 * DN_WN * j + fn;
            float2 s = reinterpret_cast<thread float2 &>(acc[i][j].thread_elements());
            if (r < rows) {
                float s0 = s.x + (hasb != 0 ? bias[r] : 0.0f);
#if DN_GELU
                s0 = dn_gelu(s0);
#endif
                op[r] = s0;
            }
            if (r + 1 < rows) {
                float s1 = s.y + (hasb != 0 ? bias[r + 1] : 0.0f);
#if DN_GELU
                s1 = dn_gelu(s1);
#endif
                op[r + 1] = s1;
            }
        }
    }
#endif
}

// out[i] = gelu(x[i]), the erf form; `out` may be `x`.
kernel void dense_gelu(
    device const float *x [[buffer(0)]],
    device float *out [[buffer(1)]],
    constant int &n [[buffer(2)]],
    uint i [[thread_position_in_grid]]) {
    if (int(i) < n) out[i] = dn_gelu(x[i]);
}

// One head's attention weights: out[t * nk + p] = softmax over p of scale * (query t . key p). A threadgroup of 32 a query:
// thread l has keys l, l + 32, ...; the largest score and the sum of the exponentials are reduced in threadgroup memory.
kernel void dense_probs(
    device const float *q [[buffer(0)]],
    device const float *k [[buffer(1)]],
    device float *out [[buffer(2)]],
    constant int &nk [[buffer(3)]],
    constant int &hd [[buffer(4)]],
    constant int &scb [[buffer(5)]],
    constant int &qs [[buffer(6)]],
    constant int &qc [[buffer(7)]],
    constant int &ks [[buffer(8)]],
    constant int &kc [[buffer(9)]],
    uint l [[thread_position_in_threadgroup]],
    uint g [[threadgroup_position_in_grid]]) {
    threadgroup float qv[256];
    threadgroup float red[32];
    device const float *qp = q + long(g) * long(qs) + long(qc);
    device float *op = out + long(g) * long(nk);
    float scale = as_type<float>(scb);
    for (int i = int(l); i < hd; i += 32) qv[i] = qp[i];
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float m = -3.0e38f;
    for (int p = int(l); p < nk; p += 32) {
        device const float *kp = k + long(p) * long(ks) + long(kc);
        float d = 0.0f;
        for (int i = 0; i < hd; i++) d = fma(qv[i], kp[i], d);
        d = d * scale;
        op[p] = d;
        m = max(m, d);
    }
    red[l] = m;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    for (uint r = 16; r > 0; r >>= 1) {
        if (l < r) red[l] = max(red[l], red[l + r]);
        threadgroup_barrier(mem_flags::mem_threadgroup);
    }
    m = red[0];
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float s = 0.0f;
    for (int p = int(l); p < nk; p += 32) {
        float e = exp(op[p] - m);
        op[p] = e;
        s += e;
    }
    red[l] = s;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    for (uint r = 16; r > 0; r >>= 1) {
        if (l < r) red[l] = red[l] + red[l + r];
        threadgroup_barrier(mem_flags::mem_threadgroup);
    }
    s = red[0];
    for (int p = int(l); p < nk; p += 32) op[p] = op[p] / s;
}
