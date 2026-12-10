// The flash attention of a prefill batch on 16 x 16 cooperative matrices (std.gpu.55 and std.gpu.61, Vulkan and CUDA where
// `coop_matrix()` holds; never Metal): the causal attention of the `ntok` tokens at positions `pos0 ..` over the half-precision
// caches (position `p`, key head `kvh` at `(p * nkv + kvh) * FC_D`), with the buffers, constants, threadgroup order and parts
// of `attn_flash_tok` (flash.h), so `attn_merge_tok` adds its parts. Where `attn_flash_tok` multiplies 8 x 8 SIMD-group
// matrices, which Vulkan makes of shuffles, this multiplies on the tensor cores.
//
// A SIMD group makes one unit: query head `h` of the 16 tokens `t0 .. t0 + 16`. The `FC_NSG` SIMD groups of a threadgroup take
// consecutive units (token chunk first, then the `rep` heads of a key head), so they share the key head and the positions, and
// the keys and values of a block of `FC_BK` positions are copied into threadgroup memory once for all of them. The queries are
// scaled by `scale` and rounded to half once. Two passes over the positions: the first makes the scores `S = Q K^T` (half
// products summed in `float`) only for each row's largest score, so the second needs no rescaling of the sums in the
// accumulators, whose lanes are the driver's: it makes the scores again, the weights `exp(s - largest)` (masked: position `p`
// counts for token `t` when `p <= pos0 + t`), rounded to half, their sum, and adds the weights times the values. The scores
// cost twice their products, a fifth of the work at a head dimension of 128. Keys and values past the batch's last
// position are read as zeros. Tokens past `ntok` have no position and are not written.
#include <metal_stdlib>
using namespace metal;

#ifndef FC_D
#define FC_D 128
#endif
#ifndef FC_BK
#define FC_BK 16
#endif
#ifndef FC_NSG
#define FC_NSG 4
#endif
// rows of the query, key and value tiles in halves (16-byte rows, 4 banks apart); rows of the weights
#define FC_LD (FC_D + 8)
#define FC_PL (FC_BK + 8)
#define FC_ND (FC_D / 16)
#define FC_NB (FC_BK / 16)

// Buffers: 0 qkv (rows of `qstride` floats, the query heads first), 1 k cache, 2 v cache, 3 out, 4 the parts. Constants: 5 pos0,
// 6 ntok, 7 nkv, 8 rep, 9 scale_bits, 10 qstride, 11 nc, 12 span. Threadgroup `g` is part `g % nc` of the threadgroup
// `g / nc % ntg` of key head `g / nc / ntg`, `ntg` the threadgroups a key head (`ceil(rep * ceil(ntok / 16) / FC_NSG)`).
kernel void attn_coop_tok(
    device const float *qkv [[buffer(0)]],
    device const half *kc [[buffer(1)]],
    device const half *vc [[buffer(2)]],
    device float *out [[buffer(3)]],
    device float *part [[buffer(4)]],
    constant int &pos0 [[buffer(5)]],
    constant int &ntok [[buffer(6)]],
    constant int &nkv [[buffer(7)]],
    constant int &rep [[buffer(8)]],
    constant int &scale_bits [[buffer(9)]],
    constant int &qstride [[buffer(10)]],
    constant int &nc [[buffer(11)]],
    constant int &span [[buffer(12)]],
    uint g [[threadgroup_position_in_grid]],
    uint tid [[thread_index_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    threadgroup half qs[FC_NSG * 16 * FC_LD];
    threadgroup half ks[FC_BK * FC_LD];
    threadgroup half vs[FC_BK * FC_LD];
    threadgroup float ss[FC_NSG * 16 * FC_BK];
    threadgroup half ps[FC_NSG * 16 * FC_PL];
    int units = rep * ((ntok + 15) / 16);
    int ntg = (units + FC_NSG - 1) / FC_NSG;
    int c = int(g) % nc;
    int rest = int(g) / nc;
    int kvh = rest / ntg;
    int u0 = rest % ntg * FC_NSG;
    int u = u0 + int(sg);
    bool live = u < units;
    int uu = live ? u : units - 1;
    int t0 = 16 * (uu / rep);
    int h = kvh * rep + uu % rep;
    int nh = nkv * rep;
    int kvs = nkv * FC_D;
    int n = pos0 + ntok;
    int lo = c * span;
    // the threadgroup's last position: its last unit's (the units' tokens only grow)
    int ul = min(u0 + FC_NSG, units) - 1;
    int hi = min(lo + span, pos0 + min(16 * (ul / rep) + 16, ntok));
    float scale = as_type<float>(scale_bits);
    threadgroup half *qw = qs + int(sg) * 16 * FC_LD;
    threadgroup float *sw = ss + int(sg) * 16 * FC_BK;
    threadgroup half *pw = ps + int(sg) * 16 * FC_PL;
    // the 16 queries, scaled, as half (zeros past `ntok`)
    for (int e = int(lane); e < 16 * FC_D / 4; e += 32) {
        int r = e / (FC_D / 4);
        int d = e % (FC_D / 4) * 4;
        int t = t0 + r;
        float4 q = live && t < ntok ? *(device const float4 *)(qkv + ulong(t) * ulong(qstride) + ulong(h * FC_D + d)) : float4(0.0f);
        qw[r * FC_LD + d] = half(q.x * scale);
        qw[r * FC_LD + d + 1] = half(q.y * scale);
        qw[r * FC_LD + d + 2] = half(q.z * scale);
        qw[r * FC_LD + d + 3] = half(q.w * scale);
    }
    // this lane's row of the scores and weights, and its half of the row's positions
    int r = int(lane) / 2;
    int c0 = int(lane) % 2 * (FC_BK / 2);
    int qp = live && t0 + r < ntok ? pos0 + t0 + r : -1;
    float m = -INFINITY;
    float l = 0.0f;
    coop_float16x16_acc o[FC_ND];
    for (int k = 0; k < FC_ND; k++) o[k] = coop_float16x16_acc(0.0f);
    for (int pass = 0; pass < 2; pass++) {
        for (int kb = lo; kb < hi; kb += FC_BK) {
            threadgroup_barrier(mem_flags::mem_threadgroup);
            // the block's keys (and in the second pass its values), 4 halves a load
            for (int e = int(tid); e < FC_BK * FC_D / 4; e += 32 * FC_NSG) {
                int i = e / (FC_D / 4);
                int d = e % (FC_D / 4) * 4;
                int p = kb + i;
                ulong at = ulong(p) * ulong(kvs) + ulong(kvh * FC_D + d);
                half4 kv = p < n ? *(device const half4 *)(kc + at) : half4(0.0f);
                ks[i * FC_LD + d] = kv.x;
                ks[i * FC_LD + d + 1] = kv.y;
                ks[i * FC_LD + d + 2] = kv.z;
                ks[i * FC_LD + d + 3] = kv.w;
                if (pass == 1) {
                    half4 vv = p < n ? *(device const half4 *)(vc + at) : half4(0.0f);
                    vs[i * FC_LD + d] = vv.x;
                    vs[i * FC_LD + d + 1] = vv.y;
                    vs[i * FC_LD + d + 2] = vv.z;
                    vs[i * FC_LD + d + 3] = vv.w;
                }
            }
            threadgroup_barrier(mem_flags::mem_threadgroup);
            for (int j = 0; j < FC_NB; j++) {
                coop_float16x16_acc s = coop_float16x16_acc(0.0f);
                for (int k = 0; k < FC_ND; k++) {
                    coop_half16x16_a a;
                    coop_half16x16_b b;
                    coop_load(a, qw + 16 * k, FC_LD, 0);
                    // the keys' tile holds rows of K, which are the columns of the product's B: column-major
                    coop_load(b, ks + 16 * j * FC_LD + 16 * k, FC_LD, 1);
                    coop_multiply_accumulate(s, a, b, s);
                }
                coop_store(s, sw + 16 * j, FC_BK, 0);
            }
            simdgroup_barrier(mem_flags::mem_threadgroup);
            if (pass == 0) {
                for (int q = 0; q < FC_BK / 2; q++) {
                    int p = kb + c0 + q;
                    float v = sw[r * FC_BK + c0 + q];
                    m = p <= qp && p < hi ? max(m, v) : m;
                }
            } else {
                for (int q = 0; q < FC_BK / 2; q++) {
                    int p = kb + c0 + q;
                    float v = sw[r * FC_BK + c0 + q];
                    half e = p <= qp && p < hi ? half(exp(v - m)) : half(0.0f);
                    pw[r * FC_PL + c0 + q] = e;
                    l += float(e);
                }
                simdgroup_barrier(mem_flags::mem_threadgroup);
                for (int j = 0; j < FC_NB; j++) {
                    coop_half16x16_a a;
                    coop_load(a, pw + 16 * j, FC_PL, 0);
                    for (int k = 0; k < FC_ND; k++) {
                        coop_half16x16_b b;
                        coop_load(b, vs + 16 * j * FC_LD + 16 * k, FC_LD, 0);
                        coop_multiply_accumulate(o[k], a, b, o[k]);
                    }
                }
            }
        }
        if (pass == 0)
            m = max(m, simd_shuffle_xor(m, 1));
    }
    l += simd_shuffle_xor(l, 1);
    // out: the sums over the sum of the weights; parts: the unnormalised sums after the largest score and the sum
    int pst = nh * nc * (FC_D + 4);
    device float *pp = part + (ulong(t0) * ulong(nh) + ulong(h)) * ulong(nc * (FC_D + 4)) + ulong(c * (FC_D + 4));
    for (int k = 0; k < FC_ND; k++) {
        simdgroup_barrier(mem_flags::mem_threadgroup);
        coop_store(o[k], sw, FC_BK, 0);
        simdgroup_barrier(mem_flags::mem_threadgroup);
        for (int q = 0; q < 8; q++) {
            int col = int(lane) % 2 * 8 + q;
            float v = sw[r * FC_BK + col];
            if (qp >= 0) {
                if (nc == 1)
                    out[ulong(t0 + r) * ulong(nh * FC_D) + ulong(h * FC_D + 16 * k + col)] = v / l;
                else
                    pp[ulong(r) * ulong(pst) + ulong(4 + 16 * k + col)] = v;
            }
        }
    }
    if (nc > 1 && qp >= 0 && int(lane) % 2 == 0) {
        pp[ulong(r) * ulong(pst)] = m;
        pp[ulong(r) * ulong(pst) + 1] = l;
    }
}
