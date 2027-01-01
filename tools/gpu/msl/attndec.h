// The attention of one decode step over a long key and value cache (std.gpu.50, `token.STEP_DEC`; Metal only): flash decoding.
// Ideas ported from MLX (https://github.com/ml-explore/mlx, MIT licence, Copyright © 2023-2024 Apple Inc.): `sdpa_vector_2pass_1`
// and `sdpa_vector_2pass_2` of mlx/backend/metal/kernels/sdpa_vector.h. What is MLX's: the positions split over many
// threadgroups, each SIMD group walking its own positions for one query head with the head dimension across its lanes (a lane a
// few numbers of the query in registers, the score by a reduction over the lanes), an online softmax in registers (the largest
// score so far, the sum of the exponentials, the unnormalised sums rescaled when the largest grows), the SIMD groups' results
// joined in threadgroup memory, and a second pass that adds the parts. What differs: a threadgroup is one KV head and all of its
// `AD_REP` query heads (grouped-query attention), `AD_NSG` SIMD groups a head walking the same rows in step, so each key and value
// row comes from memory once for the group (the other heads' loads hit the core's cache) while a thread keeps only its own head's
// query and sums (no arrays indexed by head, which a compiler can leave in memory); the rows are interleaved over the parts (part
// `c` the rows `c * AD_NG .. + AD_NG`, then `ncu * AD_NG` further, ...); the number of positions comes from `posb[1]` (the command
// buffer of `STEP_AHEAD` does not depend on the position), and from it the parts in use, `ncu`: at least `AD_MINR` rows a row
// group, at most `AD_NC` (the other threadgroups return at once, and the merge adds only those); a SIMD group loads `AD_U` rows'
// keys and values before it uses any (more loads in flight); a head dimension below 128 puts `32 / (hd / 4)` rows on a SIMD group
// at once; and the parts are those of `attn_merge_body` (largest score, sum of the exponentials, two unused, the `hd`
// unnormalised sums). The sums are in another order than `attn_two_h`'s and `attn_split_h`'s (the float modes' error).
//
// Knobs (defines in front, `quant.attn_dec_pipelines`):
//   AD_HD the head dimension: `hd / 4` a power of two from 1 to 64 (hd 4 to 256)
//   AD_REP the query heads of a KV head (1 to 16); AD_NSG SIMD groups a query head (`AD_REP * AD_NSG` at most 32)
//   AD_U rows a SIMD group loads at a time (1 to 8); AD_NC the most parts a KV head; AD_MINR the fewest rows a row group walks
//   before a further part is used
//   AD_OUTH 1: `attn_dec_merge` writes halves (half-precision activations), 0: `f32`
//   AD_MAT 1: the parts by `attn_decm` in place of `attn_dec` (below): `AD_HD` a multiple of 8 up to 128, `AD_REP` at most 8;
//   AD_NSG the SIMD groups of a threadgroup (each a part of its own), AD_U 1, 2 or 3 (2: a block's values loaded with its keys; 3: of two
//   blocks a step)
#include <metal_stdlib>
#include <metal_simdgroup_matrix>
using namespace metal;

#ifndef AD_MAT
#define AD_MAT 0
#endif

#ifndef AD_HD
#define AD_HD 128
#endif
#ifndef AD_REP
#define AD_REP 6
#endif
#ifndef AD_NSG
#define AD_NSG 2
#endif
#ifndef AD_U
#define AD_U 4
#endif
#ifndef AD_NC
#define AD_NC 32
#endif
#ifndef AD_MINR
#define AD_MINR 16
#endif
#ifndef AD_OUTH
#define AD_OUTH 1
#endif
// half4 of a row of one KV head; lanes a row; half4 a lane; rows a SIMD group at once; row groups a head
#define AD_H4 (AD_HD / 4)
#define AD_LPR (AD_H4 < 32 ? AD_H4 : 32)
#define AD_EPL (AD_H4 / AD_LPR)
#define AD_RPS (32 / AD_LPR)
#if AD_MAT
#define AD_NG 8
#else
#define AD_NG (AD_NSG * AD_RPS)
#endif

// The parts in use at `n` positions: enough that a row group walks at least `AD_MINR` rows, 1 to `AD_NC`.
static inline int attn_dec_parts(int n) {
    return clamp((n + AD_NG * AD_MINR - 1) / (AD_NG * AD_MINR), 1, AD_NC);
}

#if AD_MAT
#if AD_HD % 8 != 0 || AD_HD > 128 || AD_REP > 8
#error "attn_decm: a head dimension that is a multiple of 8 up to 128, and at most 8 query heads a KV head"
#endif
#define AD_UNROLL _Pragma("clang loop unroll(full)")
// `attn_dec`'s parts made with SIMD-group matrices: a SIMD group is one part of one KV head for all of its query heads, the rows
// of its 8 x 8 fragments (rows past `AD_REP` are zeros), so a key and a value are read once for the heads. It walks blocks of 8
// positions, every `ncu`th: the scores `Q K^T` of a block, the online softmax on each lane's two numbers of a row (the row's
// largest and sum across its four lanes, `simd_shuffle_xor` 1 and 8), then `O += P V`. No threadgroup memory and no barrier. SIMD
// group `g * AD_NSG + sg` is part `% AD_NC` of KV head `/ AD_NC`. Buffers and constants as `attn_dec`. A position past the last is
// read as the last and weighs 0.
kernel void attn_decm(
    device const float *qkv [[buffer(0)]],
    device const half *kc [[buffer(1)]],
    device const half *vc [[buffer(2)]],
    device float *part [[buffer(3)]],
    device const int *posb [[buffer(4)]],
    constant int &nkv [[buffer(5)]],
    constant int &scale_bits [[buffer(6)]],
    uint g [[threadgroup_position_in_grid]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    int n = posb[1];
    int ncu = attn_dec_parts(n);
    int id = int(g) * AD_NSG + int(sg);
    int kvh = id / AD_NC;
    int c = id % AD_NC;
    if (c >= ncu) return;
    // this lane's two numbers of a fragment: row `fm`, columns `fn` and `fn + 1`
    int qid = int(lane) / 4;
    int fm = (qid & 4) + (int(lane) / 2) % 4;
    int fn = (qid & 2) * 2 + (int(lane) % 2) * 2;
    float scale = as_type<float>(scale_bits);
    simdgroup_float8x8 q[AD_HD / 8];
    simdgroup_float8x8 o[AD_HD / 8];
    AD_UNROLL
    for (int j = 0; j < AD_HD / 8; j++) {
        device const float *qp = qkv + (kvh * AD_REP + min(fm, AD_REP - 1)) * AD_HD + 8 * j + fn;
        reinterpret_cast<thread float2 &>(q[j].thread_elements()) = fm < AD_REP ? float2(qp[0], qp[1]) * scale : float2(0.0f);
        reinterpret_cast<thread float2 &>(o[j].thread_elements()) = float2(0.0f);
    }
    float m = -INFINITY;
    float l = 0.0f;
    int rs = nkv * AD_HD;
    device const half *kb = kc + kvh * AD_HD + fm;
    device const half *vb = vc + kvh * AD_HD + fn;
#if AD_U > 2
    // two blocks a step: blocks `c` and `c + ncu` of every `2 * ncu`, one softmax step for both
#define AD_B 2
#else
#define AD_B 1
#endif
    for (int t0 = 8 * c; t0 < n; t0 += 8 * ncu * AD_B) {
        simdgroup_half8x8 k[AD_B][AD_HD / 8];
#if AD_U > 1
        simdgroup_half8x8 v[AD_B][AD_HD / 8];
#endif
        AD_UNROLL
        for (int b = 0; b < AD_B; b++) {
            int tb = t0 + 8 * ncu * b;
            // the keys' fragments transposed: row a number of the head, column a position
            device const half *k0 = kb + min(tb + fn, n - 1) * rs;
            device const half *k1 = kb + min(tb + fn + 1, n - 1) * rs;
            AD_UNROLL
            for (int j = 0; j < AD_HD / 8; j++) reinterpret_cast<thread half2 &>(k[b][j].thread_elements()) = half2(k0[8 * j], k1[8 * j]);
#if AD_U > 1
            device const half *v0 = vb + min(tb + fm, n - 1) * rs;
            AD_UNROLL
            for (int j = 0; j < AD_HD / 8; j++) reinterpret_cast<thread half2 &>(v[b][j].thread_elements()) = half2(v0[8 * j], v0[8 * j + 1]);
#endif
        }
        simdgroup_barrier(mem_flags::mem_none);
        float2 s[AD_B];
        float mn = m;
        AD_UNROLL
        for (int b = 0; b < AD_B; b++) {
            int tb = t0 + 8 * ncu * b;
            simdgroup_float8x8 sc = simdgroup_float8x8(0.0f);
            AD_UNROLL
            for (int j = 0; j < AD_HD / 8; j++) simdgroup_multiply_accumulate(sc, q[j], k[b][j], sc);
            s[b] = reinterpret_cast<thread float2 &>(sc.thread_elements());
            if (tb + fn >= n) s[b].x = -INFINITY;
            if (tb + fn + 1 >= n) s[b].y = -INFINITY;
            mn = max(mn, max(s[b].x, s[b].y));
        }
        mn = max(mn, simd_shuffle_xor(mn, ushort(1)));
        mn = max(mn, simd_shuffle_xor(mn, ushort(8)));
        float f = exp(m - mn);
        float2 p[AD_B];
        float ps = 0.0f;
        AD_UNROLL
        for (int b = 0; b < AD_B; b++) {
            p[b] = float2(exp(s[b].x - mn), exp(s[b].y - mn));
            ps += p[b].x + p[b].y;
        }
        ps += simd_shuffle_xor(ps, ushort(1));
        ps += simd_shuffle_xor(ps, ushort(8));
        l = fma(l, f, ps);
        m = mn;
        AD_UNROLL
        for (int j = 0; j < AD_HD / 8; j++) {
            thread float2 &oj = reinterpret_cast<thread float2 &>(o[j].thread_elements());
            oj = oj * f;
        }
#if AD_U <= 1
        simdgroup_half8x8 v[AD_B][AD_HD / 8];
        device const half *v0 = vb + min(t0 + fm, n - 1) * rs;
        AD_UNROLL
        for (int j = 0; j < AD_HD / 8; j++) reinterpret_cast<thread half2 &>(v[0][j].thread_elements()) = half2(v0[8 * j], v0[8 * j + 1]);
#endif
        simdgroup_barrier(mem_flags::mem_none);
        AD_UNROLL
        for (int b = 0; b < AD_B; b++) {
            simdgroup_float8x8 pm;
            reinterpret_cast<thread float2 &>(pm.thread_elements()) = p[b];
            AD_UNROLL
            for (int j = 0; j < AD_HD / 8; j++) simdgroup_multiply_accumulate(o[j], pm, v[b][j], o[j]);
        }
    }
    if (fm >= AD_REP) return;
    device float *pp = part + ulong((kvh * AD_REP + fm) * AD_NC + c) * ulong(AD_HD + 4);
    AD_UNROLL
    for (int j = 0; j < AD_HD / 8; j++) {
        float2 e = reinterpret_cast<thread float2 &>(o[j].thread_elements());
        pp[4 + 8 * j + fn] = e.x;
        pp[5 + 8 * j + fn] = e.y;
    }
    if (fn == 0) {
        pp[0] = m;
        pp[1] = l;
    }
}
#else
// Threadgroup `g` (`AD_REP * AD_NSG` SIMD groups) is part `g % AD_NC` of KV head `g / AD_NC`; SIMD group `sg` is query head
// `kvh * AD_REP + sg % AD_REP`. Buffers: 0 the stacked q, k, v (`f32`, the query of head `h` at `h * hd`), 1 the key cache,
// 2 the value cache (halves, position-major: position `t` of KV head `kvh` at `(t * nkv + kvh) * hd`), 3 the parts
// (`(h * AD_NC + c) * (hd + 4)` floats for query head `h`), 4 `posb` (`posb[1]` positions). Constants: 5 nkv, 6 the scale's bits.
kernel void attn_dec(
    device const float *qkv [[buffer(0)]],
    device const half4 *kc [[buffer(1)]],
    device const half4 *vc [[buffer(2)]],
    device float *part [[buffer(3)]],
    device const int *posb [[buffer(4)]],
    constant int &nkv [[buffer(5)]],
    constant int &scale_bits [[buffer(6)]],
    uint g [[threadgroup_position_in_grid]],
    uint lid [[thread_position_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    threadgroup float4 red4[AD_REP * AD_NG * AD_H4];
    threadgroup float redm[AD_REP * AD_NG];
    threadgroup float redl[AD_REP * AD_NG];
    int n = posb[1];
    int ncu = attn_dec_parts(n);
    int kvh = int(g) / AD_NC;
    int c = int(g) % AD_NC;
    // a part not in use: the whole threadgroup returns before any barrier
    if (c >= ncu) return;
    int r = int(sg) % AD_REP;
    int hs = int(sg) / AD_REP;
    int sub = int(lane) / AD_LPR;
    int e = int(lane) % AD_LPR;
    int grp = hs * AD_RPS + sub;
    float scale = as_type<float>(scale_bits);
    // this SIMD group's query head, times the scale, a lane its `AD_EPL` float4
    device const float4 *q4 = (device const float4 *)(qkv + (kvh * AD_REP + r) * AD_HD);
    float4 q[AD_EPL];
    float4 o[AD_EPL];
    for (int k = 0; k < AD_EPL; k++) {
        q[k] = q4[e + k * AD_LPR] * scale;
        o[k] = float4(0.0f);
    }
    float m = -INFINITY;
    float l = 0.0f;
    int stride = ncu * AD_NG;
    int first = c * AD_NG + grp;
    // the same number of steps for every lane of the SIMD group (the reductions are across its lanes): those of its first rows
    int first0 = c * AD_NG + hs * AD_RPS;
    int rows0 = n > first0 ? (n - first0 + stride - 1) / stride : 0;
    int steps = (rows0 + AD_U - 1) / AD_U;
    int rs = nkv * AD_H4;
    device const half4 *kb = kc + kvh * AD_H4 + e;
    device const half4 *vb = vc + kvh * AD_H4 + e;
    for (int it = 0; it < steps; it++) {
        // the `AD_U` rows' keys and values first; a row past the last is read as the last and weighs 0
        half4 kr[AD_U][AD_EPL];
        half4 vr[AD_U][AD_EPL];
        float s[AD_U];
        for (int u = 0; u < AD_U; u++) {
            int t = first + (it * AD_U + u) * stride;
            int tl = min(t, n - 1);
            for (int k = 0; k < AD_EPL; k++) {
                kr[u][k] = kb[tl * rs + k * AD_LPR];
                vr[u][k] = vb[tl * rs + k * AD_LPR];
            }
        }
        float mn = m;
        for (int u = 0; u < AD_U; u++) {
            float4 a = float4(kr[u][0]) * q[0];
            for (int k = 1; k < AD_EPL; k++) a = fma(float4(kr[u][k]), q[k], a);
            float d = (a.x + a.y) + (a.z + a.w);
            for (int off = AD_LPR / 2; off > 0; off /= 2) d += simd_shuffle_xor(d, ushort(off));
            s[u] = first + (it * AD_U + u) * stride < n ? d : -INFINITY;
            mn = max(mn, s[u]);
        }
        // no live score yet: every weight is 0 (exp(-inf))
        float base = mn == -INFINITY ? 0.0f : mn;
        float f = exp(m - base);
        float ls = 0.0f;
        for (int k = 0; k < AD_EPL; k++) o[k] = o[k] * f;
        for (int u = 0; u < AD_U; u++) {
            float p = exp(s[u] - base);
            ls += p;
            for (int k = 0; k < AD_EPL; k++) o[k] = fma(float4(vr[u][k]), float4(p), o[k]);
        }
        l = fma(l, f, ls);
        m = mn;
    }
    // each head's row groups joined: their largest score, then each group's sums times exp(its largest - that), added
    if (e == 0) {
        redm[r * AD_NG + grp] = m;
        redl[r * AD_NG + grp] = l;
    }
    for (int k = 0; k < AD_EPL; k++) red4[(r * AD_NG + grp) * AD_H4 + e + k * AD_LPR] = o[k];
    threadgroup_barrier(mem_flags::mem_threadgroup);
    for (int j = int(lid); j < AD_REP * AD_H4; j += AD_REP * AD_NSG * 32) {
        int hr = j / AD_H4;
        int d4 = j % AD_H4;
        float mx = -INFINITY;
        for (int i = 0; i < AD_NG; i++) mx = max(mx, redm[hr * AD_NG + i]);
        float4 a = float4(0.0f);
        float t = 0.0f;
        for (int i = 0; i < AD_NG; i++) {
            float mi = redm[hr * AD_NG + i];
            float fi = mi == -INFINITY ? 0.0f : exp(mi - mx);
            a = fma(red4[(hr * AD_NG + i) * AD_H4 + d4], float4(fi), a);
            t = fma(redl[hr * AD_NG + i], fi, t);
        }
        device float *pp = part + ulong((kvh * AD_REP + hr) * AD_NC + c) * ulong(AD_HD + 4);
        ((device float4 *)(pp + 4))[d4] = a;
        if (d4 == 0) {
            pp[0] = mx;
            pp[1] = t;
        }
    }
}

#endif

// The parts in use of each query head added (threadgroup `h`, `hd / 4` threads): the sum over the parts of each part's sums times
// `exp(its largest - the largest)`, over the same sum of the parts' exponentials, as `attn_merge_body`; to `out + h * hd`, halves
// with `AD_OUTH`, else `f32`. Buffers: 0 the parts, 1 the output, 2 `posb`.
kernel void attn_dec_merge(
    device const float *part [[buffer(0)]],
#if AD_OUTH
    device half4 *out [[buffer(1)]],
#else
    device float4 *out [[buffer(1)]],
#endif
    device const int *posb [[buffer(2)]],
    uint h [[threadgroup_position_in_grid]],
    uint lid [[thread_position_in_threadgroup]]) {
    if (int(lid) >= AD_H4) return;
    int ncu = attn_dec_parts(posb[1]);
    device const float *pp = part + ulong(int(h) * AD_NC) * ulong(AD_HD + 4);
    // the parts' largest scores and sums loaded together (a loop of constant length, the parts not in use skipped)
    float pm[AD_NC];
    float mx = -INFINITY;
    for (int c = 0; c < AD_NC; c++) {
        pm[c] = c < ncu ? pp[c * (AD_HD + 4)] : -INFINITY;
        mx = max(mx, pm[c]);
    }
    float tot = 0.0f;
    float4 o = float4(0.0f);
    for (int c = 0; c < AD_NC; c++) {
        if (c < ncu) {
            device const float *pc = pp + c * (AD_HD + 4);
            float f = pm[c] == -INFINITY ? 0.0f : exp(pm[c] - mx);
            tot = fma(pc[1], f, tot);
            o = fma(((device const float4 *)(pc + 4))[lid], float4(f), o);
        }
    }
#if AD_OUTH
    out[int(h) * AD_H4 + int(lid)] = half4(o / tot);
#else
    out[int(h) * AD_H4 + int(lid)] = o / tot;
#endif
}
