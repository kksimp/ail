// The attention of one decode step over a long key and value cache (std.gpu.50, `token.STEP_DEC`; Metal only): flash decoding.
// Ideas ported from MLX (https://github.com/ml-explore/mlx, MIT licence, Copyright © 2023-2024 Apple Inc.): `sdpa_vector_2pass_1`
// and `sdpa_vector_2pass_2` of mlx/backend/metal/kernels/sdpa_vector.h. What is MLX's: the positions split over many
// threadgroups, each SIMD group walking its own positions with the head dimension across its lanes (a lane a few numbers of the
// query in registers, the score by a reduction over the lanes), an online softmax in registers (the largest score so far, the sum
// of the exponentials, the unnormalised sums rescaled when the largest grows), the SIMD groups' results joined in threadgroup
// memory, and a second pass that adds the parts. What differs: a threadgroup is one KV head and all of its `AD_REP` query heads
// (grouped-query attention), so each key and value row is read once for the group, not once a query head; the rows are
// interleaved over the threadgroups (`nc` parts, part `c` the rows `c * AD_NG .. + AD_NG`, then `nc * AD_NG` further, ...), so every
// part has work at any position and the grid does not depend on it; the number of positions comes from `posb[1]` (the command
// buffer of `STEP_AHEAD` does not depend on the position); a SIMD group loads `AD_U` rows' keys and values before it uses any
// (more loads in flight); a head dimension below 128 puts `32 / (hd / 4)` rows on a SIMD group at once; and the parts are those of
// `attn_merge_body` (largest score, sum of the exponentials, two unused, the `hd` unnormalised sums) so `attn_dec_merge` adds them
// as `attn_merge_h` and `attn_merge_tok` do. The sums are in another order than `attn_two_h`'s and `attn_split_h`'s (the float
// modes' error).
//
// Knobs (defines in front, `token.dec_pipelines`):
//   AD_HD the head dimension: `hd / 4` a power of two from 1 to 64 (hd 4 to 256)
//   AD_REP the query heads of a KV head (1 to 16)
//   AD_NSG SIMD groups a threadgroup (1 to 8); AD_U rows a SIMD group loads at a time (1 to 8)
//   AD_OUTH 1: `attn_dec_merge` writes halves (half-precision activations), 0: `f32`
#include <metal_stdlib>
using namespace metal;

#ifndef AD_HD
#define AD_HD 128
#endif
#ifndef AD_REP
#define AD_REP 6
#endif
#ifndef AD_NSG
#define AD_NSG 8
#endif
#ifndef AD_U
#define AD_U 4
#endif
#ifndef AD_OUTH
#define AD_OUTH 1
#endif
// half4 of a row of one KV head; lanes a row; half4 a lane; rows a SIMD group at once; row groups a threadgroup
#define AD_H4 (AD_HD / 4)
#define AD_LPR (AD_H4 < 32 ? AD_H4 : 32)
#define AD_EPL (AD_H4 / AD_LPR)
#define AD_RPS (32 / AD_LPR)
#define AD_NG (AD_NSG * AD_RPS)

// Threadgroup `g` is part `g % nc` of KV head `g / nc`. Buffers: 0 the stacked q, k, v (`f32`, the query of head `h` at `h * hd`),
// 1 the key cache, 2 the value cache (halves, position-major: position `t` of KV head `kvh` at `(t * nkv + kvh) * hd`), 3 the
// parts (`(h * nc + c) * (hd + 4)` floats for query head `h`), 4 `posb` (`posb[1]` positions). Constants: 5 nkv, 6 nc, 7 the
// scale's bits.
kernel void attn_dec(
    device const float *qkv [[buffer(0)]],
    device const half4 *kc [[buffer(1)]],
    device const half4 *vc [[buffer(2)]],
    device float *part [[buffer(3)]],
    device const int *posb [[buffer(4)]],
    constant int &nkv [[buffer(5)]],
    constant int &nc [[buffer(6)]],
    constant int &scale_bits [[buffer(7)]],
    uint g [[threadgroup_position_in_grid]],
    uint lid [[thread_position_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    threadgroup float4 red4[AD_NG * AD_H4];
    threadgroup float redm[AD_NG * AD_REP];
    threadgroup float redl[AD_NG * AD_REP];
    int n = posb[1];
    int kvh = int(g) / nc;
    int c = int(g) % nc;
    int sub = int(lane) / AD_LPR;
    int e = int(lane) % AD_LPR;
    int grp = int(sg) * AD_RPS + sub;
    float scale = as_type<float>(scale_bits);
    // the group's queries, times the scale, a lane its `AD_EPL` float4 of each
    float4 q[AD_REP][AD_EPL];
    float m[AD_REP];
    float l[AD_REP];
    float4 o[AD_REP][AD_EPL];
    for (int r = 0; r < AD_REP; r++) {
        device const float4 *q4 = (device const float4 *)(qkv + (kvh * AD_REP + r) * AD_HD);
        for (int k = 0; k < AD_EPL; k++) {
            q[r][k] = q4[e + k * AD_LPR] * scale;
            o[r][k] = float4(0.0f);
        }
        m[r] = -INFINITY;
        l[r] = 0.0f;
    }
    int stride = nc * AD_NG;
    int first = c * AD_NG + grp;
    // the same number of steps for every lane of the SIMD group (the reductions are across its lanes): those of its first rows
    int first0 = c * AD_NG + int(sg) * AD_RPS;
    int rows0 = n > first0 ? (n - first0 + stride - 1) / stride : 0;
    int steps = (rows0 + AD_U - 1) / AD_U;
    int rs = nkv * AD_H4;
    device const half4 *kb = kc + kvh * AD_H4 + e;
    device const half4 *vb = vc + kvh * AD_H4 + e;
    for (int it = 0; it < steps; it++) {
        // the `AD_U` rows' keys and values first; a row past the last is read as the last and weighs 0
        half4 kr[AD_U][AD_EPL];
        half4 vr[AD_U][AD_EPL];
        bool live[AD_U];
        for (int u = 0; u < AD_U; u++) {
            int t = first + (it * AD_U + u) * stride;
            live[u] = t < n;
            int tl = min(t, n - 1);
            for (int k = 0; k < AD_EPL; k++) {
                kr[u][k] = kb[tl * rs + k * AD_LPR];
                vr[u][k] = vb[tl * rs + k * AD_LPR];
            }
        }
        for (int r = 0; r < AD_REP; r++) {
            float s[AD_U];
            float mn = m[r];
            for (int u = 0; u < AD_U; u++) {
                float4 a = float4(kr[u][0]) * q[r][0];
                for (int k = 1; k < AD_EPL; k++) a = fma(float4(kr[u][k]), q[r][k], a);
                float d = (a.x + a.y) + (a.z + a.w);
                for (int off = AD_LPR / 2; off > 0; off /= 2) d += simd_shuffle_xor(d, ushort(off));
                s[u] = live[u] ? d : -INFINITY;
                mn = max(mn, s[u]);
            }
            // no live score yet: every weight is 0 (exp(-inf))
            float base = mn == -INFINITY ? 0.0f : mn;
            float f = exp(m[r] - base);
            float ls = 0.0f;
            for (int k = 0; k < AD_EPL; k++) o[r][k] = o[r][k] * f;
            for (int u = 0; u < AD_U; u++) {
                float p = exp(s[u] - base);
                ls += p;
                for (int k = 0; k < AD_EPL; k++) o[r][k] = fma(float4(vr[u][k]), float4(p), o[r][k]);
            }
            l[r] = fma(l[r], f, ls);
            m[r] = mn;
        }
    }
    // the row groups joined: each head's largest score, then each group's sums times exp(its largest - that), added
    if (e == 0)
        for (int r = 0; r < AD_REP; r++) redm[grp * AD_REP + r] = m[r];
    threadgroup_barrier(mem_flags::mem_threadgroup);
    for (int r = 0; r < AD_REP; r++) {
        float mx = -INFINITY;
        for (int i = 0; i < AD_NG; i++) mx = max(mx, redm[i * AD_REP + r]);
        float f = mx == -INFINITY ? 0.0f : exp(m[r] - mx);
        if (e == 0) redl[grp * AD_REP + r] = l[r] * f;
        for (int k = 0; k < AD_EPL; k++) red4[grp * AD_H4 + e + k * AD_LPR] = o[r][k] * f;
        threadgroup_barrier(mem_flags::mem_threadgroup);
        device float *pp = part + ulong((kvh * AD_REP + r) * nc + c) * ulong(AD_HD + 4);
        for (int j = int(lid); j < AD_H4; j += AD_NSG * 32) {
            float4 a = float4(0.0f);
            for (int i = 0; i < AD_NG; i++) a += red4[i * AD_H4 + j];
            ((device float4 *)(pp + 4))[j] = a;
        }
        if (lid == 0u) {
            float t = 0.0f;
            for (int i = 0; i < AD_NG; i++) t += redl[i * AD_REP + r];
            pp[0] = mx;
            pp[1] = t;
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
    }
}

// The `nc` parts of each query head added (threadgroup `h`, `hd / 4` threads): the sum over the parts of each part's sums times
// `exp(its largest - the largest)`, over the same sum of the parts' exponentials, as `attn_merge_body`; to `out + h * hd`, halves
// with `AD_OUTH`, else `f32`. Buffers: 0 the parts, 1 the output. Constants: 2 nc.
kernel void attn_dec_merge(
    device const float *part [[buffer(0)]],
#if AD_OUTH
    device half4 *out [[buffer(1)]],
#else
    device float4 *out [[buffer(1)]],
#endif
    constant int &nc [[buffer(2)]],
    uint h [[threadgroup_position_in_grid]],
    uint lid [[thread_position_in_threadgroup]]) {
    if (int(lid) >= AD_H4) return;
    device const float *pp = part + ulong(int(h) * nc) * ulong(AD_HD + 4);
    float mx = -INFINITY;
    for (int c = 0; c < nc; c++) mx = max(mx, pp[c * (AD_HD + 4)]);
    float tot = 0.0f;
    float4 o = float4(0.0f);
    for (int c = 0; c < nc; c++) {
        device const float *pc = pp + c * (AD_HD + 4);
        float f = pc[0] == -INFINITY ? 0.0f : exp(pc[0] - mx);
        tot = fma(pc[1], f, tot);
        o = fma(((device const float4 *)(pc + 4))[lid], float4(f), o);
    }
#if AD_OUTH
    out[int(h) * AD_H4 + int(lid)] = half4(o / tot);
#else
    out[int(h) * AD_H4 + int(lid)] = o / tot;
#endif
}
