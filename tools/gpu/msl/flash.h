// The flash attention of a prefill batch (std.gpu.55, float modes): the causal attention of the `ntok` tokens at positions
// `pos0 ..` over the half-precision caches (position `p`, key head `kvh` at `(p * nkv + kvh) * FA_D`), streamed in blocks of
// `FA_BK` positions with an online softmax, so no score is kept past its block and each key and value is read once for 8 tokens
// of a head (and, through the cache, for the `rep` heads of its group in the threadgroup), where `attn_two_tok` reads them once
// a token and head.
//
// A SIMD group makes one unit: query head `h` (of key head `kvh`, `rep` query heads a key head) of the 8 tokens `t0 .. t0 + 8`
// (rows of 8 x 8 matrices). Units are ordered token chunk first, then head, so the `FA_NSG` SIMD groups of a threadgroup share a
// key head and nearly the same positions. With `nc` parts a threadgroup's SIMD groups take the positions `c * span ..` +`span`
// of part `c` (`span` a multiple of `FA_BK`) and write their largest scores, the sums of their exponentials and their
// unnormalised sums to `part` in the layout `attn_merge_tok` adds; with one part they write the attention to `out` (f32,
// token-major `nh * FA_D` numbers a token).
//
// A block: the scores `S = Q K^T` (8 x `FA_BK`) with SIMD-group matrices (the query f32, the keys half, the sums f32), scaled,
// masked (position `p` counts for token `t` when `p <= pos0 + t`) and turned into weights against the running largest score;
// the sums so far are multiplied by `exp(old largest - new largest)` (a diagonal matrix) and the block's weights times its
// values (half) added. Keys and values are read 8 positions at a time up to the SIMD group's last position rounded up to 8:
// the caller keeps that inside the caches (the positions past the written ones are zero or earlier keys and values, std.gpu.3,
// and their weights are 0). Tokens past `ntok` have zero queries, no position and are not written. No threadgroup barrier: the SIMD groups run apart. `FA_D` (the head dimension, a
// multiple of 8) and `FA_BK` (32 or 64) are set by the defines in front.
#include <metal_stdlib>
#include <metal_simdgroup_matrix>
using namespace metal;

#ifndef FA_D
#define FA_D 128
#endif
#ifndef FA_BK
#define FA_BK 32
#endif
#ifndef FA_NSG
#define FA_NSG 4
#endif
#define FA_ND (FA_D / 8)
#define FA_NB (FA_BK / 8)
// a SIMD group's threadgroup floats: the block's scores (8 x FA_BK), then the diagonal (8 x 8)
#define FA_SGM (8 * FA_BK + 64)

// Buffers: 0 qkv (rows of `qstride` floats, the query heads first), 1 k cache, 2 v cache, 3 out, 4 the parts. Constants: 5 pos0,
// 6 ntok, 7 nkv, 8 rep, 9 scale_bits, 10 qstride, 11 nc, 12 span. Threadgroup `g` is part `g % nc` of the threadgroup
// `g / nc % ntg` of key head `g / nc / ntg`, `ntg` the threadgroups a key head (`ceil(rep * ceil(ntok / 8) / FA_NSG)`).
kernel void attn_flash_tok(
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
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    threadgroup float smem[FA_NSG * FA_SGM];
    threadgroup float *ss = smem + int(sg) * FA_SGM;
    threadgroup float *dg = ss + 8 * FA_BK;
    int units = rep * ((ntok + 7) / 8);
    int ntg = (units + FA_NSG - 1) / FA_NSG;
    int c = int(g) % nc;
    int rest = int(g) / nc;
    int kvh = rest / ntg;
    int u = rest % ntg * FA_NSG + int(sg);
    if (u >= units) return;
    int t0 = 8 * (u / rep);
    int h = kvh * rep + u % rep;
    int nh = nkv * rep;
    int kvs = nkv * FA_D;
    int lo = c * span;
    int hi = min(lo + span, pos0 + min(t0 + 8, ntok));
    float scale = as_type<float>(scale_bits);
    device const half *kb0 = kc + kvh * FA_D;
    device const half *vb0 = vc + kvh * FA_D;
    // the 8 queries, through threadgroup memory 8 columns at a time (zeros past `ntok`)
    simdgroup_float8x8 mq[FA_ND];
    for (int k = 0; k < FA_ND; k++) {
        for (int e = int(lane); e < 64; e += 32) {
            int t = t0 + e / 8;
            dg[e] = t < ntok ? qkv[ulong(t) * ulong(qstride) + ulong(h * FA_D + 8 * k + e % 8)] : 0.0f;
        }
        simdgroup_barrier(mem_flags::mem_threadgroup);
        simdgroup_load(mq[k], dg, 8);
        simdgroup_barrier(mem_flags::mem_threadgroup);
    }
    dg[lane] = 0.0f;
    dg[lane + 32] = 0.0f;
    simdgroup_float8x8 mo[FA_ND];
    for (int k = 0; k < FA_ND; k++) mo[k] = simdgroup_float8x8(0.0f);
    float m[8];
    float l[8];
    for (int j = 0; j < 8; j++) {
        m[j] = -INFINITY;
        l[j] = 0.0f;
    }
    for (int kb = lo; kb < hi; kb += FA_BK) {
        // the block's 8-position slices below `hi` (a loop with a bound known only when it runs, so the SPIR-V translation
        // does not unroll it); the scores of the others are stale and masked
        int nb = min(FA_NB, (hi - kb + 7) / 8);
        for (int i = 0; i < nb; i++) {
            device const half *kp = kb0 + ulong(kb + 8 * i) * ulong(kvs);
            simdgroup_float8x8 s = simdgroup_float8x8(0.0f);
            for (int k = 0; k < FA_ND; k++) {
                simdgroup_half8x8 mk;
                simdgroup_load(mk, kp + 8 * k, kvs, ulong2(0, 0), true);
                simdgroup_multiply_accumulate(s, mq[k], mk, s);
            }
            simdgroup_store(s, ss + 8 * i, FA_BK);
        }
        simdgroup_barrier(mem_flags::mem_threadgroup);
        // the online softmax of each row: a lane a position (two with FA_BK 64)
        for (int j = 0; j < 8; j++) {
            int qp = t0 + j < ntok ? pos0 + t0 + j : -1;
            float sv[FA_BK / 32];
            float mx = -INFINITY;
            for (int q = 0; q < FA_BK / 32; q++) {
                int col = int(lane) + 32 * q;
                int p = kb + col;
                float v = ss[j * FA_BK + col] * scale;
                v = p <= qp && p < hi ? v : -INFINITY;
                sv[q] = v;
                mx = max(mx, v);
            }
            mx = simd_max(mx);
            float mn = max(m[j], mx);
            float a = mn == -INFINITY ? 0.0f : exp(m[j] - mn);
            float ps = 0.0f;
            for (int q = 0; q < FA_BK / 32; q++) {
                float e = sv[q] == -INFINITY ? 0.0f : exp(sv[q] - mn);
                ss[j * FA_BK + int(lane) + 32 * q] = e;
                ps += e;
            }
            l[j] = l[j] * a + simd_sum(ps);
            m[j] = mn;
            if (lane == 0u) dg[9 * j] = a;
        }
        simdgroup_barrier(mem_flags::mem_threadgroup);
        simdgroup_float8x8 md;
        simdgroup_load(md, dg, 8);
        for (int k = 0; k < FA_ND; k++) simdgroup_multiply(mo[k], md, mo[k]);
        for (int i = 0; i < nb; i++) {
            simdgroup_float8x8 mp;
            simdgroup_load(mp, ss + 8 * i, FA_BK);
            device const half *vp = vb0 + ulong(kb + 8 * i) * ulong(kvs);
            for (int k = 0; k < FA_ND; k++) {
                simdgroup_half8x8 mv;
                simdgroup_load(mv, vp + 8 * k, kvs);
                simdgroup_multiply_accumulate(mo[k], mp, mv, mo[k]);
            }
        }
        simdgroup_barrier(mem_flags::mem_threadgroup);
    }
    // out: the sums over the sum of the weights; parts: the unnormalised sums after the largest score and the sum
    int pst = nh * nc * (FA_D + 4);
    device float *pp = part + (ulong(t0) * ulong(nh) + ulong(h)) * ulong(nc * (FA_D + 4)) + ulong(c * (FA_D + 4));
    for (int k = 0; k < FA_ND; k++) {
        simdgroup_store(mo[k], ss, 8);
        simdgroup_barrier(mem_flags::mem_threadgroup);
        for (int e = int(lane); e < 64; e += 32) {
            int r = e / 8;
            float tot = 0.0f;
            for (int j = 0; j < 8; j++) tot = j == r ? l[j] : tot;
            if (t0 + r < ntok) {
                if (nc == 1)
                    out[ulong(t0 + r) * ulong(nh * FA_D) + ulong(h * FA_D + 8 * k + e % 8)] = ss[e] / tot;
                else
                    pp[ulong(r) * ulong(pst) + ulong(4 + 8 * k + e % 8)] = ss[e];
            }
        }
        simdgroup_barrier(mem_flags::mem_threadgroup);
    }
    if (nc > 1 && lane < 8u && t0 + int(lane) < ntok) {
        float mm = -INFINITY;
        float ll = 0.0f;
        for (int j = 0; j < 8; j++) {
            mm = j == int(lane) ? m[j] : mm;
            ll = j == int(lane) ? l[j] : ll;
        }
        pp[ulong(lane) * ulong(pst)] = mm;
        pp[ulong(lane) * ulong(pst) + 1] = ll;
    }
}
