// The flash attention of a prefill batch in the shape of MLX's prefill attention (std.gpu.55, `attn_flash_mx`; Metal only): the
// results of `attn_flash_tok` of flash.h (same buffers, constants, parts and outputs; the float modes' error) with the keys and
// values staged in threadgroup memory and the softmax in registers. Algorithm ported from MLX (https://github.com/ml-explore/mlx,
// MIT licence, Copyright © 2023-2024 Apple Inc.): `attention` of mlx/backend/metal/kernels/steel/attn/kernels/steel_attention.h
// and `BaseMMAFrag` of steel/attn/mma.h. What is MLX's: a threadgroup of `FM_NSG` SIMD groups, each 8 query rows (an 8 x 8
// fragment's rows), walks the keys and values in blocks of `FM_BK` positions (16 for a head dimension of 128) that its threads
// copy into threadgroup memory as half precision, rows padded by 8 halves (no bank conflicts for the fragment loads); the scores
// `S = Q K^T` stay in the SIMD group's fragments, and the online softmax works on each lane's two numbers of a fragment row
// (`thread_elements`, the lane's coordinates from `get_coord`), the row's largest score and sum across the four lanes of the row
// (`simd_shuffle_xor` 1 and 8), the sums so far rescaled in place, `exp2` with the scale times log2(e) folded into the queries;
// the weights' fragments are the left operand of `O += P V` as they are; the causal limit ends the block walk.
// What differs: the query rows of a threadgroup are (token, query head) pairs of one key head, token-major (row `R` is token
// `R / rep`, head `kvh * rep + R % rep`), so the `rep` heads of a group share each staged key and value and a batch of a few
// tokens still fills its fragments; the queries stay in registers (f32, or half with `FM_QH`), the threadgroups of the last
// tokens (the longest walks) start first, `FM_PF` loads the next block into registers before this block's products, and with
// `nc` parts (positions `c * span ..` +`span`) the threadgroup writes `attn_merge_tok`'s parts (largest score, natural log, and
// the sum of the exponentials, then the unnormalised sums) instead of the output.
//
// Positions past the threadgroup's last token's own (or its part's end) are never read: their rows of the tiles are zeros and
// their weights 0. Knobs (each a define in front, std/gpu/quant.ail `FlashMx`):
//   FM_D the head dimension (a multiple of 8, at most 128); FM_BK 16, 32 or 64 positions a block (both tiles fit 32 KiB)
//   FM_TR 1 or 2 fragments of 8 rows a SIMD group (2: each staged key and value fragment feeds two products)
//   FM_NSG 2, 4 or 8 SIMD groups a threadgroup; FM_PF 0 or 1 (1: the next block's loads before this block's products)
//   FM_QH 1: the queries as half-precision fragments (half the registers; the queries rounded to half; not with FM_KF, FM_QT)
//   FM_KF 1: the fragments of the tiles loaded element by element and converted to float (MLX's: float x float products);
//   0: `simdgroup_load` of half fragments (float x half products)
//   FM_QT 1: the queries in threadgroup memory as half (MLX's), a fragment loaded for each product instead of held in 32
//   registers a lane (the queries rounded to half)
//   FM_WIN 1: a symmetric window (kksimp/ail#2902): constant 13, `win`, above 0 limits query token `t` (its index in the
//   batch) to positions `t - win .. t + win`, besides the causal limit `pos0 + t` (for no causal limit, `pos0` is `nk - 1`
//   and `span` is `nk`, one part); 0: no window. The block walk covers the threadgroup's own window only. A query with no position in
//   its window gets zeros (one part; a query with no position in any part is not defined).
#include <metal_stdlib>
#include <metal_simdgroup_matrix>
using namespace metal;

#ifndef FM_D
#define FM_D 128
#endif
#ifndef FM_BK
#define FM_BK 16
#endif
#ifndef FM_TR
#define FM_TR 1
#endif
#ifndef FM_NSG
#define FM_NSG 4
#endif
#ifndef FM_PF
#define FM_PF 1
#endif
#ifndef FM_QH
#define FM_QH 0
#endif
#ifndef FM_KF
#define FM_KF 0
#endif
#ifndef FM_QT
#define FM_QT 0
#endif
#ifndef FM_WIN
#define FM_WIN 0
#endif
#if FM_QH && (FM_KF || FM_QT)
#error "FM_QH is for queries in registers with half fragments"
#endif
// every loop over registers (fragments, rows, chunks) unrolled, so no array of them is indexed at run time (which would put it
// in memory); MLX's `STEEL_PRAGMA_UNROLL`
#ifdef __METAL_VERSION__
#define FM_UNROLL _Pragma("clang loop unroll(full)")
#else
#define FM_UNROLL
#endif
// fragments along the head and along a block, the padded row of a tile, rows and threads a threadgroup, the 16-byte chunks of a
// tile and the chunks a thread copies a block
#define FM_ND (FM_D / 8)
#define FM_NB (FM_BK / 8)
#define FM_LD (FM_D + 8)
#define FM_RPT (8 * FM_TR * FM_NSG)
#define FM_NT (32 * FM_NSG)
#define FM_CH (FM_BK * FM_D / 8)
#define FM_PFN ((FM_CH + FM_NT - 1) / FM_NT)
// a masked score (finite, so no infinity meets the fast-math `exp2`)
#define FM_NEG (-1.0e30f)
#if FM_QH
#define FM_QM simdgroup_half8x8
#define FM_QE2 half2
#else
#define FM_QM simdgroup_float8x8
#define FM_QE2 float2
#endif
#define FM_EL(m) reinterpret_cast<thread float2 &>((m).thread_elements())
#define FM_QEL(m) reinterpret_cast<thread FM_QE2 &>((m).thread_elements())

// The block at position `b` into this thread's registers: chunk `e = tid + FM_NT * q` is position `b + e / (FM_D / 8)`, halves
// `e % (FM_D / 8) * 8 ..` +8 of the key head's row; zeros past `hi`.
#define FM_LOADR(b)                                                                                                            \
    do {                                                                                                                       \
        FM_UNROLL for (int q = 0; q < FM_PFN; q++) {                                                                           \
            int e = int(tid) + FM_NT * q;                                                                                      \
            int p = (b) + e / (FM_D / 8);                                                                                      \
            rk[q] = uint4(0);                                                                                                  \
            rv[q] = uint4(0);                                                                                                  \
            if (e < FM_CH && p < hi) {                                                                                         \
                ulong o = ulong(p) * ulong(kvs) + ulong(kvh * FM_D + e % (FM_D / 8) * 8);                                      \
                rk[q] = *(device const uint4 *)(kc + o);                                                                       \
                rv[q] = *(device const uint4 *)(vc + o);                                                                       \
            }                                                                                                                  \
        }                                                                                                                      \
    } while (0)

// Buffers: 0 qkv (rows of `qstride` floats, the query heads first), 1 k cache, 2 v cache (half, position `p` and key head `kvh` at
// `(p * nkv + kvh) * FM_D`), 3 out, 4 the parts. Constants: 5 pos0, 6 ntok, 7 nkv, 8 rep, 9 scale_bits, 10 qstride, 11 nc, 12 span
// (as `attn_flash_tok`). Threadgroup `g` is part `g % nc` of key head `g / nc % nkv`, rows `FM_RPT * (nrb - 1 - g / nc / nkv) ..`
// +`FM_RPT` of the `ntok * rep` of that key head (`nrb` blocks of rows).
kernel void attn_flash_mx(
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
#if FM_WIN
    constant int &win [[buffer(13)]],
#endif
    uint g [[threadgroup_position_in_grid]],
    uint tid [[thread_index_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    threadgroup half ks[FM_BK * FM_LD];
    threadgroup half vs[FM_BK * FM_LD];
#if FM_QT
    threadgroup half qt[FM_RPT * FM_LD];
#endif
    int nr = ntok * rep;
    int nrb = (nr + FM_RPT - 1) / FM_RPT;
    int c = int(g) % nc;
    int rest = int(g) / nc;
    int kvh = rest % nkv;
    int r0 = (nrb - 1 - rest / nkv) * FM_RPT;
    int nh = nkv * rep;
    int kvs = nkv * FM_D;
    // the positions of the threadgroup's part up to its last token's own, and of this SIMD group's rows
    int lo = c * span;
    int hi = min(lo + span, pos0 + min(ntok - 1, (r0 + FM_RPT - 1) / rep) + 1);
    int sr0 = r0 + int(sg) * 8 * FM_TR;
    int shi = sr0 < nr ? min(hi, pos0 + min(ntok - 1, (sr0 + 8 * FM_TR - 1) / rep) + 1) : lo;
#if FM_WIN
    // the walk from the first token's window to the last token's; a SIMD group also skips the blocks below its own (`slo`)
    int slo = lo;
    if (win > 0) {
        hi = min(hi, min(ntok - 1, (r0 + FM_RPT - 1) / rep) + win + 1);
        shi = min(shi, min(ntok - 1, (sr0 + 8 * FM_TR - 1) / rep) + win + 1);
        slo = max(lo, sr0 / rep - win);
        lo = max(lo, r0 / rep - win);
    }
#endif
    // this lane's two numbers of an 8 x 8 fragment: row `fm`, columns `fn` and `fn + 1` (MLX `BaseMMAFrag::get_coord`); the
    // four lanes of a row differ in lane bits 0 and 3
    int qid = int(lane) / 4;
    int fm = (qid & 4) + (int(lane) / 2) % 4;
    int fn = (qid & 2) * 2 + (int(lane) % 2) * 2;
    // this lane's rows: token, query head and position (-1 past the batch)
    int rt[FM_TR];
    int rh[FM_TR];
    int qp[FM_TR];
    float qs = as_type<float>(scale_bits) * 1.4426950408889634f;
#if !FM_QT
    FM_QM mq[FM_TR][FM_ND];
#endif
    simdgroup_float8x8 mo[FM_TR][FM_ND];
    float m[FM_TR];
    float l[FM_TR];
    FM_UNROLL for (int i = 0; i < FM_TR; i++) {
        int r = sr0 + 8 * i + fm;
        rt[i] = r / rep;
        rh[i] = kvh * rep + r % rep;
        qp[i] = r < nr ? pos0 + rt[i] : -1;
        device const float *qr = qkv + ulong(r < nr ? rt[i] : 0) * ulong(qstride) + ulong(rh[i] * FM_D + fn);
        FM_UNROLL for (int k = 0; k < FM_ND; k++) {
            float2 v = r < nr ? float2(qr[8 * k], qr[8 * k + 1]) * qs : float2(0.0f);
#if FM_QT
            // this SIMD group's own rows (read by it only, after the block loop's first barrier)
            *(threadgroup half2 *)(qt + (int(sg) * 8 * FM_TR + 8 * i + fm) * FM_LD + 8 * k + fn) = half2(v);
#else
            FM_QEL(mq[i][k]) = FM_QE2(v);
#endif
            FM_EL(mo[i][k]) = float2(0.0f);
        }
        m[i] = FM_NEG;
        l[i] = 0.0f;
    }
    uint4 rk[FM_PFN];
    uint4 rv[FM_PFN];
#if FM_PF
    if (lo < hi) FM_LOADR(lo);
#endif
    for (int kb = lo; kb < hi; kb += FM_BK) {
#if !FM_PF
        FM_LOADR(kb);
#endif
        threadgroup_barrier(mem_flags::mem_threadgroup);
        FM_UNROLL for (int q = 0; q < FM_PFN; q++) {
            int e = int(tid) + FM_NT * q;
            if (e < FM_CH) {
                int at = e / (FM_D / 8) * FM_LD + e % (FM_D / 8) * 8;
                *(threadgroup uint4 *)(ks + at) = rk[q];
                *(threadgroup uint4 *)(vs + at) = rv[q];
            }
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
#if FM_PF
        if (kb + FM_BK < hi) FM_LOADR(kb + FM_BK);
#endif
        // a SIMD group whose rows all end before the block only waits at the barriers
        if (kb >= shi) continue;
#if FM_WIN
        if (kb + FM_BK <= slo) continue;
#endif
        // the scores: S[i][j] = Q[i] K^T, block slice j (positions kb + 8 j ..), from the tile transposed
        simdgroup_float8x8 s[FM_TR][FM_NB];
        FM_UNROLL for (int i = 0; i < FM_TR; i++)
            FM_UNROLL for (int j = 0; j < FM_NB; j++) FM_EL(s[i][j]) = float2(0.0f);
        FM_UNROLL for (int k = 0; k < FM_ND; k++) {
#if FM_QT
            // the queries' fragments of column block k from the threadgroup's copy
#if FM_KF
            simdgroup_float8x8 qf[FM_TR];
            FM_UNROLL for (int i = 0; i < FM_TR; i++) {
                threadgroup const half *qp2 = qt + (int(sg) * 8 * FM_TR + 8 * i + fm) * FM_LD + 8 * k + fn;
                FM_EL(qf[i]) = float2(float(qp2[0]), float(qp2[1]));
            }
#else
            simdgroup_half8x8 qf[FM_TR];
            FM_UNROLL for (int i = 0; i < FM_TR; i++)
                simdgroup_load(qf[i], qt + (int(sg) * 8 * FM_TR + 8 * i) * FM_LD + 8 * k, FM_LD);
#endif
#define FM_QA(i, k) qf[i]
#else
#define FM_QA(i, k) mq[i][k]
#endif
            FM_UNROLL for (int j = 0; j < FM_NB; j++) {
#if FM_KF
                // B's element (dim 8 k + fm, position 8 j + fn + e) as float (MLX's element loads)
                simdgroup_float8x8 mk;
                threadgroup const half *kp = ks + (8 * j + fn) * FM_LD + 8 * k + fm;
                FM_EL(mk) = float2(float(kp[0]), float(kp[FM_LD]));
#else
                simdgroup_half8x8 mk;
                simdgroup_load(mk, ks + 8 * j * FM_LD + 8 * k, FM_LD, ulong2(0, 0), true);
#endif
                FM_UNROLL for (int i = 0; i < FM_TR; i++) simdgroup_multiply_accumulate(s[i][j], FM_QA(i, k), mk, s[i][j]);
            }
        }
        // the online softmax of this lane's row: masked (position past the row's own or the part's end), the row's largest
        // score, the weights against the new largest, the sums so far rescaled
        FM_UNROLL for (int i = 0; i < FM_TR; i++) {
            float mx = FM_NEG;
            FM_UNROLL for (int j = 0; j < FM_NB; j++) {
                int p = kb + 8 * j + fn;
                float2 sv = FM_EL(s[i][j]);
                sv.x = p <= qp[i] && p < hi ? sv.x : FM_NEG;
                sv.y = p + 1 <= qp[i] && p + 1 < hi ? sv.y : FM_NEG;
#if FM_WIN
                if (win > 0) {
                    sv.x = p >= rt[i] - win && p <= rt[i] + win ? sv.x : FM_NEG;
                    sv.y = p + 1 >= rt[i] - win && p + 1 <= rt[i] + win ? sv.y : FM_NEG;
                }
#endif
                FM_EL(s[i][j]) = sv;
                mx = max(mx, max(sv.x, sv.y));
            }
            mx = max(mx, simd_shuffle_xor(mx, ushort(1)));
            mx = max(mx, simd_shuffle_xor(mx, ushort(8)));
            float mn = max(m[i], mx);
            float a = exp2(m[i] - mn);
            float ps = 0.0f;
            FM_UNROLL for (int j = 0; j < FM_NB; j++) {
                float2 sv = FM_EL(s[i][j]);
                sv.x = sv.x > 0.5f * FM_NEG ? exp2(sv.x - mn) : 0.0f;
                sv.y = sv.y > 0.5f * FM_NEG ? exp2(sv.y - mn) : 0.0f;
                FM_EL(s[i][j]) = sv;
                ps += sv.x + sv.y;
            }
            ps += simd_shuffle_xor(ps, ushort(1));
            ps += simd_shuffle_xor(ps, ushort(8));
            l[i] = l[i] * a + ps;
            m[i] = mn;
            FM_UNROLL for (int k = 0; k < FM_ND; k++) FM_EL(mo[i][k]) = FM_EL(mo[i][k]) * a;
        }
        // O += P V: the weights' fragments times the tile's values
        FM_UNROLL for (int k = 0; k < FM_ND; k++) {
            FM_UNROLL for (int j = 0; j < FM_NB; j++) {
#if FM_KF
                // B's element (position 8 j + fm, dim 8 k + fn + e) as float
                simdgroup_float8x8 mv;
                threadgroup const half *vp = vs + (8 * j + fm) * FM_LD + 8 * k + fn;
                FM_EL(mv) = float2(float(vp[0]), float(vp[1]));
#else
                simdgroup_half8x8 mv;
                simdgroup_load(mv, vs + 8 * j * FM_LD + 8 * k, FM_LD);
#endif
                FM_UNROLL for (int i = 0; i < FM_TR; i++) simdgroup_multiply_accumulate(mo[i][k], s[i][j], mv, mo[i][k]);
            }
        }
    }
    // out: the sums over the sum of the weights (f32, token-major `nh * FM_D` a token); parts: `attn_merge_tok`'s layout, the
    // largest score back in natural-log units (one lane a row)
    FM_UNROLL for (int i = 0; i < FM_TR; i++) {
        if (qp[i] < 0) continue;
        if (nc == 1) {
#if FM_WIN
            float inv = l[i] > 0.0f ? 1.0f / l[i] : 0.0f;
#else
            float inv = 1.0f / l[i];
#endif
            device float *op = out + ulong(rt[i]) * ulong(nh * FM_D) + ulong(rh[i] * FM_D + fn);
            FM_UNROLL for (int k = 0; k < FM_ND; k++) *(device float2 *)(op + 8 * k) = FM_EL(mo[i][k]) * inv;
        } else {
            device float *pp = part + (ulong(rt[i]) * ulong(nh) + ulong(rh[i])) * ulong(nc * (FM_D + 4)) + ulong(c * (FM_D + 4));
            FM_UNROLL for (int k = 0; k < FM_ND; k++) *(device float2 *)(pp + 4 + 8 * k + fn) = FM_EL(mo[i][k]);
            if ((int(lane) & 9) == 0) {
                pp[0] = m[i] * 0.6931471805599453f;
                pp[1] = l[i];
            }
        }
    }
}
