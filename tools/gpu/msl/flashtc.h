// The flash attention of a prefill batch on 16 x 16 cooperative matrices (std.gpu.55, std.gpu.61; Vulkan with
// `VK_KHR_cooperative_matrix` and CUDA from sm_75, where std.gpu.ptx lowers the matrices to `ldmatrix` and `mma.sync`; Metal
// never builds it). The numbers are those of `attn_flash_tok` (flash.h): the causal attention of the `ntok` tokens at positions
// `pos0 ..` over the half caches (position `p`, key head `kvh` at `(p * nkv + kvh) * FT_D`), an online softmax over blocks of
// 64 positions, out f32 token-major (`nh * FT_D` a token) or the parts `attn_merge_tok` adds. The products are the tensor
// cores' half products summed in `float`: the queries and the weights are rounded to half (the keys and values are half).
//
// A threadgroup is 4 SIMD groups and 64 rows of one key head: row `r` (of the `ntok * rep` rows of key head `kvh`) is token
// `r / rep` of query head `kvh * rep + r % rep`, so the `rep` heads of a group (GQA) and about `64 / rep` tokens share each key
// and value read; SIMD group `sg` owns rows `16 sg ..` +16. A block of 64 positions: the threadgroup copies its keys and values
// to threadgroup memory (zeros past the last position it reads, so stale cache contents never count), each SIMD group makes its
// scores `S = Q K^T` (16 x 64, four accumulators), then in two halves of 32 positions: the scores through threadgroup memory to
// the lanes (two lanes a row, 16 positions each), scaled (by `scale * log2(e)`, so `exp2`), masked (position `p` counts for row
// `r` when `p <= pos0 + r / rep`), the running largest score and sum of weights updated in f32, the sums so far multiplied by
// `exp2(old largest - new largest)` (a matrix of that factor in each row, element by element), and the weights (half) times
// the values added. Blocks run up to the threadgroup's last token (whole blocks past it are skipped); with `nc` parts part `c`
// takes the positions `c * span ..` +`span` (`span` a multiple of 64). `FT_D` (a multiple of 16, at most 128) is set by the
// define in front.
#include <metal_stdlib>
using namespace metal;

#ifndef FT_D
#define FT_D 128
#endif
#define FT_ND (FT_D / 16)
// halves a row of the key, value and query tiles: a multiple of 8 (16-byte rows for `ldmatrix`), rows 4 banks apart
#define FT_LD (FT_D + 8)
// floats a row of a SIMD group's scores (32 positions) and halves a row of its weights
#define FT_SLD 36
#define FT_PLD 40

// Buffers: 0 qkv (rows of `qstride` floats, the query heads first), 1 k cache, 2 v cache, 3 out, 4 the parts. Constants: 5 pos0,
// 6 ntok, 7 nkv, 8 rep, 9 scale_bits, 10 qstride, 11 nc, 12 span. Threadgroup `g` is part `g % nc` of key head `g / nc % nkv`,
// row tile `nrt - 1 - g / nc / nkv` (`nrt = ceil(ntok * rep / 64)`; the longest first).
kernel void attn_flash_tc(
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
    // keys (first the queries), values, each SIMD group's scores and weights (48 KB at `FT_D` 128)
    threadgroup half ks[64 * FT_LD];
    threadgroup half vs[64 * FT_LD];
    threadgroup float ss[4 * 16 * FT_SLD];
    threadgroup half ps[4 * 16 * FT_PLD];
    int nrows = ntok * rep;
    int nrt = (nrows + 63) / 64;
    int c = int(g) % nc;
    int rest = int(g) / nc;
    int kvh = rest % nkv;
    int r0 = (nrt - 1 - rest / nkv) * 64;
    int nh = nkv * rep;
    int kvs = nkv * FT_D;
    int lo = c * span;
    int hi = min(lo + span, pos0 + (min(r0 + 64, nrows) - 1) / rep + 1);
    float scale = as_type<float>(scale_bits) * 1.44269504f;
    threadgroup float *sw = ss + int(sg) * (16 * FT_SLD);
    threadgroup half *pw = ps + int(sg) * (16 * FT_PLD);
    // this lane's row of the softmax: row `rj` of the SIMD group, positions `16 hf ..` +16 of each half block
    int rj = int(lane) / 2;
    int hf = int(lane) % 2;
    int row = r0 + 16 * int(sg) + rj;
    int qp = row < nrows ? pos0 + row / rep : -1;
    // the queries (rows of `FT_D / 4` float4s, zeros past the last row), rounded to half, into the matrices
    for (int e = int(tid); e < 64 * (FT_D / 4); e += 128) {
        int r = r0 + e / (FT_D / 4);
        int col = e % (FT_D / 4) * 4;
        float4 q = float4(0.0f);
        if (r < nrows)
            q = *(device const float4 *)(qkv + ulong(r / rep) * ulong(qstride) + ulong((kvh * rep + r % rep) * FT_D + col));
        int at = e / (FT_D / 4) * FT_LD + col;
        ks[at] = half(q.x);
        ks[at + 1] = half(q.y);
        ks[at + 2] = half(q.z);
        ks[at + 3] = half(q.w);
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    coop_half16x16_a mq[FT_ND];
    for (int d = 0; d < FT_ND; d++) coop_load(mq[d], ks + int(sg) * 16 * FT_LD + 16 * d, FT_LD, 0);
    coop_float16x16_acc mo[FT_ND];
    for (int d = 0; d < FT_ND; d++) mo[d] = coop_float16x16_acc(0.0f);
    float m = -INFINITY;
    float l = 0.0f;
    device const half *kb0 = kc + kvh * FT_D;
    device const half *vb0 = vc + kvh * FT_D;
    for (int kb = lo; kb < hi; kb += 64) {
        // every SIMD group is done with the last block's weights and values (and the queries)
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (int e = int(tid); e < 64 * (FT_D / 4); e += 128) {
            int r = e / (FT_D / 4);
            int col = e % (FT_D / 4) * 4;
            int p = kb + r;
            // raw halves (no half constant: a zero is the bits 0)
            uint2 kw = uint2(0u);
            uint2 vw = uint2(0u);
            if (p < hi) {
                ulong o = ulong(p) * ulong(kvs) + ulong(col);
                kw = *(device const uint2 *)(kb0 + o);
                vw = *(device const uint2 *)(vb0 + o);
            }
            int at = r * FT_LD + col;
            half2 k01 = as_type<half2>(kw.x);
            half2 k23 = as_type<half2>(kw.y);
            half2 v01 = as_type<half2>(vw.x);
            half2 v23 = as_type<half2>(vw.y);
            ks[at] = k01.x;
            ks[at + 1] = k01.y;
            ks[at + 2] = k23.x;
            ks[at + 3] = k23.y;
            vs[at] = v01.x;
            vs[at + 1] = v01.y;
            vs[at + 2] = v23.x;
            vs[at + 3] = v23.y;
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (int hb = 0; hb < 2; hb++) {
            // S = Q K^T for 32 positions: the key tile holds rows of positions, which are the columns of the product's B
            // (column-major)
            coop_float16x16_acc s[2];
            for (int n = 0; n < 2; n++) s[n] = coop_float16x16_acc(0.0f);
            for (int d = 0; d < FT_ND; d++) {
                for (int n = 0; n < 2; n++) {
                    coop_half16x16_b mk;
                    coop_load(mk, ks + (32 * hb + 16 * n) * FT_LD + 16 * d, FT_LD, 1);
                    coop_multiply_accumulate(s[n], mq[d], mk, s[n]);
                }
            }
            simdgroup_barrier(mem_flags::mem_threadgroup);
            coop_store(s[0], sw, FT_SLD, 0);
            coop_store(s[1], sw + 16, FT_SLD, 0);
            simdgroup_barrier(mem_flags::mem_threadgroup);
            float v[16];
            float mx = -INFINITY;
            for (int i = 0; i < 16; i++) {
                int p = kb + 32 * hb + 16 * hf + i;
                float x = sw[rj * FT_SLD + 16 * hf + i] * scale;
                x = p <= qp && p < hi ? x : -INFINITY;
                v[i] = x;
                mx = max(mx, x);
            }
            mx = max(mx, simd_shuffle_xor(mx, 1u));
            float mn = max(m, mx);
            float a = mn == -INFINITY ? 0.0f : exp2(m - mn);
            float ps = 0.0f;
            for (int i = 0; i < 16; i++) {
                float e = v[i] == -INFINITY ? 0.0f : exp2(v[i] - mn);
                pw[rj * FT_PLD + 16 * hf + i] = half(e);
                ps += e;
            }
            ps += simd_shuffle_xor(ps, 1u);
            l = l * a + ps;
            m = mn;
            simdgroup_barrier(mem_flags::mem_threadgroup);
            // the factor of each row in every column of a 16 x 16 matrix (over the scores, read already)
            for (int i = 0; i < 8; i++) sw[rj * FT_SLD + 8 * hf + i] = a;
            simdgroup_barrier(mem_flags::mem_threadgroup);
            coop_float16x16_acc md;
            coop_load(md, sw, FT_SLD, 0);
            for (int d = 0; d < FT_ND; d++) mo[d] = mo[d] * md;
            for (int kk = 0; kk < 2; kk++) {
                coop_half16x16_a mp;
                coop_load(mp, pw + 16 * kk, FT_PLD, 0);
                for (int d = 0; d < FT_ND; d++) {
                    coop_half16x16_b mv;
                    coop_load(mv, vs + (32 * hb + 16 * kk) * FT_LD + 16 * d, FT_LD, 0);
                    coop_multiply_accumulate(mo[d], mp, mv, mo[d]);
                }
            }
        }
    }
    // out: the sums over the sum of the weights; parts: the unnormalised sums, the largest score (natural log) and the sum
    bool valid = row < nrows;
    int t = valid ? row / rep : 0;
    int h = kvh * rep + (valid ? row % rep : 0);
    device float *pp = part + (ulong(t) * ulong(nh) + ulong(h)) * ulong(nc * (FT_D + 4)) + ulong(c * (FT_D + 4));
    device float *op = out + ulong(t) * ulong(nh * FT_D) + ulong(h * FT_D);
    for (int d = 0; d < FT_ND; d++) {
        simdgroup_barrier(mem_flags::mem_threadgroup);
        coop_store(mo[d], sw, FT_SLD, 0);
        simdgroup_barrier(mem_flags::mem_threadgroup);
        if (valid) {
            for (int i = 0; i < 8; i++) {
                float o = sw[rj * FT_SLD + 8 * hf + i];
                int col = 16 * d + 8 * hf + i;
                if (nc == 1)
                    op[col] = o / l;
                else
                    pp[4 + col] = o;
            }
        }
    }
    if (nc > 1 && valid && hf == 0) {
        pp[0] = m == -INFINITY ? m : m * 0.693147181f;
        pp[1] = l;
    }
}
