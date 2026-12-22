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
#include "tile.h"

// Buffers: 0 weights, 1 x, 2 bias, 3 out. Row `r` of token `t` goes to `out[t * ostride + obase + r]`; the weights start at
// 16-bit number `wat` of their buffer; `bias[r]` is added where `hasb`,
// and where `add` the result goes on top of the number `out` holds there.
static inline void dense_put(device float *o, float s, float b, int add) {
    s = s + b;
#if DN_GELU
    s = dn_gelu(s);
#endif
    if (add != 0) s = o[0] + s;
    o[0] = s;
}
#define DN_PUT(t, r, s) dense_put(out + (long(t) * long(ostride) + long(obase + (r))), s, hasb != 0 ? bias[r] : 0.0f, add)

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
    constant int &add [[buffer(11)]],
    uint tg [[threadgroup_position_in_grid]],
    uint tid [[thread_index_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
#include "tile_begin.h"
    int nrt = (rows + DN_BN - 1) / DN_BN;
    int r0 = (int(tg) % nrt) * DN_BN;
    int t0 = (int(tg) / nrt) * DN_BM;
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
#include "tile_step.h"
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
            DN_PUT(t, r, smem[e]);
        }
    }
#else
    // unrolled in full, so `acc` is never indexed by a variable (see gemmx.h)
    DN_UNROLL
    for (int i = 0; i < DN_TM; i++) {
        int t = t0 + tm + 8 * DN_WM * i + fm;
        if (t >= ntok) continue;
        DN_UNROLL
        for (int j = 0; j < DN_TN; j++) {
            int r = r0 + tn + 8 * DN_WN * j + fn;
            float2 s = reinterpret_cast<thread float2 &>(acc[i][j].thread_elements());
            if (r < rows) {
                DN_PUT(t, r, s.x);
            }
            if (r + 1 < rows) {
                DN_PUT(t, r + 1, s.y);
            }
        }
    }
#endif
}

// dense_gemm's product for one token, in the stream form of gemvs.h (ADR 1459): the weights are read once and memory sets the pace,
// so there are no tiles. A threadgroup is 8 SIMD groups that share 2 rows; a lane reads 8 numbers of each at a step, a SIMD group
// every eighth run of 256. Always in f32. Buffers and constants as dense_gemm.
kernel void dense_gemv(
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
    constant int &add [[buffer(11)]],
    uint tg [[threadgroup_position_in_grid]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    threadgroup float red[16];
    int r0 = int(tg) * 2;
    // the last threadgroup of an odd number of rows makes its row twice
    int r1 = min(r0 + 1, rows - 1);
    device const ushort *w0 = w + long(wat) + long(r0) * long(cols);
    device const ushort *w1 = w + long(wat) + long(r1) * long(cols);
    float s0 = 0.0f;
    float s1 = 0.0f;
    for (int c = (int(sg) * 32 + int(lane)) * 8; c < cols; c += 2048) {
        float4 a0 = dn_w(w0 + c, cols - c);
        float4 a1 = float4(0.0f);
        float4 b0 = dn_w(w1 + c, cols - c);
        float4 b1 = float4(0.0f);
        float4 u0 = dn_x(x + c, cols - c);
        float4 u1 = float4(0.0f);
        if (c + 4 < cols) {
            a1 = dn_w(w0 + c + 4, cols - c - 4);
            b1 = dn_w(w1 + c + 4, cols - c - 4);
            u1 = dn_x(x + c + 4, cols - c - 4);
        }
        s0 += dot(a0, u0) + dot(a1, u1);
        s1 += dot(b0, u0) + dot(b1, u1);
    }
    s0 = simd_sum(s0);
    s1 = simd_sum(s1);
    if (lane == 0) {
        red[sg * 2] = s0;
        red[sg * 2 + 1] = s1;
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (sg == 0 && lane < 2) {
        int r = r0 + int(lane);
        float s = 0.0f;
        for (int g = 0; g < 8; g++) s += red[g * 2 + int(lane)];
        if (r < rows && ntok > 0) {
            DN_PUT(0, r, s);
        }
    }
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
