// Fused integer dot and fold kernels of the f32 decode profile (std.gpu.37, ADR 1371): one threadgroup of 32 threads makes the `lanes` outputs of a row, one
// finished `f32` each from the weights and the quantised activations, with no integer sums in memory. Thread `t`
// of a round does the integer sum of group `g0 + t` exactly as the block kernels do (`block_u4i8`, `block_q4_0`, `block_q8_0`,
// `block_q4_k`), forms its term with `fold32_term` (fold32.h, the one definition of the term) and thread 0 adds the 32 terms in group order, from 0.0f: the
// order of `fold_f32`, so the result equals `Ops32.fold` of the same sums, bit for bit.
// Buffers: 0 weights, 1 to 3 the activations of plane 0, 1 and 2 (`acts.block_i8`, `lanes` lanes; modes 1, 3 and 4 read only
// plane 0 and 0 and 2 need all three), 4 `sc`, 5 `bi` (the `Ops32.fold` scale buffers, read as 16-bit halves; for Q4_0, Q8_0 and
// Q4_K they are the weight buffer itself), 6 `sx`, 7 `cx`, 8 `xs` (`f32`, `lanes * groups`), 9 `out` (`rows * lanes` `f32`).
// Constants from 10: groups, lanes, mode, soff, srow, sgrp, boff, brow, bgrp, sfmt, r0, then `rb` and `gb` (u4i8: bytes of a
// row, bytes of a group; a multiple of 16 each) where the format has them. A thread group is one row: `row = gid`, the outputs `row * lanes + lane`.
#include "fold32.h"
#define FQ_ARGS uint lid [[thread_position_in_threadgroup]], uint gid [[threadgroup_position_in_grid]]
#ifndef __METAL_VERSION__
#undef FQ_ARGS
#define FQ_ARGS uint lid, uint gid
#endif

// The sum of `gb` packed 4-bit weights against `gb` activation bytes at the low and `gb` at the high nibbles: block_u4i8.
static inline int fq_u4i8(device const uint *wp, device const uint *xt, uint c0, uint gb, uint lanes, uint lane) {
    int total = 0;
    for (uint k0 = 0; k0 < gb / 4u; k0 += 4u) {
        short4 s = short4(0);
        for (uint k = k0; k < k0 + 4u; k++) {
            uint wv = wp[k];
            short4 lo = short4(as_type<char4>(xt[(c0 / 4u + k) * lanes + lane]));
            short4 hi = short4(as_type<char4>(xt[(c0 / 4u + gb / 4u + k) * lanes + lane]));
            s += short4(as_type<uchar4>(wv & 0x0F0F0F0Fu)) * lo + short4(as_type<uchar4>((wv >> 4) & 0x0F0F0F0Fu)) * hi;
        }
        total += int(s.x) + int(s.y) + int(s.z) + int(s.w);
    }
    return total;
}

// Q4_0 block `b` of the row at `wp` (16-bit halves; 18 bytes a block): the sum of (nibble - 8) * x.
static inline int fq_q40(thread const uint *wv, device const uint *xt, uint block, uint lanes, uint lane) {
    short4 s = short4(0);
    uint xi = block * 8u * lanes + lane;
    for (uint k = 0; k < 4u; k++) {
        uint v = wv[k];
        short4 xl = short4(as_type<char4>(xt[xi + k * lanes]));
        short4 xh = short4(as_type<char4>(xt[xi + (k + 4u) * lanes]));
        s += (short4(as_type<uchar4>(v & 0x0F0F0F0Fu)) - short4(8)) * xl + (short4(as_type<uchar4>((v >> 4) & 0x0F0F0F0Fu)) - short4(8)) * xh;
    }
    return int(s.x) + int(s.y) + int(s.z) + int(s.w);
}

// Q8_0 block `b`: the sum of w * x, in float (a block's products and sums stay below 2^24, so each is exact).
static inline int fq_q80(thread const uint *wv, device const uint *xt, uint block, uint lanes, uint lane) {
    float4 acc = float4(0.0f);
    uint xi = block * 8u * lanes + lane;
    for (uint k = 0; k < 8u; k++) {
        uint v = wv[k];
        acc = fma(float4(as_type<char4>(v)), float4(as_type<char4>(xt[xi + k * lanes])), acc);
    }
    return int((acc.x + acc.y) + (acc.z + acc.w));
}

// Q4_K sub-block `j` (0..7) of super-block `block` (144 bytes; 4-byte aligned): sc * sum(q * x) and m * sum(x), as one
// iteration of block_q4_k. Their sums over j are sumi and summs (integers: the order of the sum does not matter).
static inline void fq_q4k_sub(thread const uint *ws, thread const uint *wq, device const uint *xt, uint block, uint lanes, uint lane, uint j, thread int &sumi, thread int &summs) {
    uint s0 = ws[0];
    uint s1 = ws[1];
    uint s2 = ws[2];
    uint xi = block * 64u * lanes + lane;
    uint shift = (j & 1u) * 4u;
    short4 dt = short4(0);
    short4 xs = short4(0);
    for (uint k = 0; k < 8u; k++) {
        short4 x = short4(as_type<char4>(xt[xi + (j * 8u + k) * lanes]));
        xs += x;
        dt += short4(as_type<uchar4>((wq[k] >> shift) & 0x0F0F0F0Fu)) * x;
    }
    int sc;
    int m;
    if (j < 4u) {
        sc = int((s0 >> (8u * (j & 3u))) & 63u);
        m = int((s1 >> (8u * (j & 3u))) & 63u);
    } else {
        uint lo = (s2 >> (8u * (j & 3u))) & 255u;
        uint hi = (s0 >> (8u * (j & 3u))) & 255u;
        uint mh = (s1 >> (8u * (j & 3u))) & 255u;
        sc = int((lo & 15u) | ((hi >> 6) << 4));
        m = int((lo >> 4) | ((mh >> 6) << 4));
    }
    sumi = sc * (int(dt.x) + int(dt.y) + int(dt.z) + int(dt.w));
    summs = m * (int(xs.x) + int(xs.y) + int(xs.z) + int(xs.w));
}

#define FQ_PARAMS \
    device const uchar *w [[buffer(0)]], device const uint *x0 [[buffer(1)]], device const uint *x1 [[buffer(2)]], \
    device const uint *x2 [[buffer(3)]], device const ushort *sc [[buffer(4)]], device const ushort *bi [[buffer(5)]], \
    device const float *sx [[buffer(6)]], device const float *cx [[buffer(7)]], device const float *xs [[buffer(8)]], \
    device float *out [[buffer(9)]], constant int &groups [[buffer(10)]], constant int &lanes [[buffer(11)]], \
    constant int &mode [[buffer(12)]], constant int &soff [[buffer(13)]], constant int &srow [[buffer(14)]], \
    constant int &sgrp [[buffer(15)]], constant int &boff [[buffer(16)]], constant int &brow [[buffer(17)]], \
    constant int &bgrp [[buffer(18)]], constant int &sfmt [[buffer(19)]], constant int &r0 [[buffer(20)]]

// `FQ_R` (1, 2 or 4; a pipeline compiles it in, `#define FQ_R n` in front) rows a threadgroup, with `FQ_R * lanes <= 32` and
// `rows` a multiple of `FQ_R`. A threadgroup of 32 threads makes the `lanes` outputs of each of its rows (`row = gid * FQ_R + rr`),
// so the weights of a row are read once and every lane reuses them. Thread `t` of a round does group `g0 + t` for each row and
// lane in turn (PRE loads the group's weights into registers; SUMS sets `a0`, `a1`, `a2` from them, `lane` and `g`), the terms
// go to `terms[(rr * lanes + lane) * 32 + t]`, and thread `u` < `FQ_R * lanes` adds the terms of (row `u / lanes`, lane
// `u % lanes`) in group order from 0.0f: the adds of different rows run on different threads at once.
#ifndef FQ_R
#define FQ_R 1
#endif
// `FQ_NO` (a pipeline compiles it in) is the most outputs a threadgroup makes: `FQ_R * lanes <= FQ_NO <= 32`. The threadgroup
// arrays are sized by it, since a dispatch pays for the threadgroup memory its kernel declares (2 KB against 16 KB took one
// M2 kernel from 45 to 133 ms); a job whose `FQ_R * lanes` is more writes nothing.
#ifndef FQ_NO
#define FQ_NO 32
#endif
#define FQ_FOLD(PRE, SUMS)                                                                                             \
    if (lanes * FQ_R > FQ_NO)                                                                                           \
        return;                                                                                                         \
    threadgroup float terms[32 * FQ_NO];                                                                                \
    E32Acc acc;                                                                                                         \
    e32_acc_init(acc);                                                                                                  \
    for (int g0 = 0; g0 < groups; g0 += 32) {                                                                           \
        int g = g0 + int(lid);                                                                                          \
        for (int rr = 0; rr < FQ_R; rr++) {                                                                             \
            int row = int(gid) * FQ_R + rr;                                                                             \
            PRE                                                                                                         \
            for (int lane = 0; lane < lanes; lane++) {                                                                  \
                float term = 0.0f;                                                                                      \
                if (g < groups) {                                                                                       \
                    int a0 = 0;                                                                                         \
                    int a1 = 0;                                                                                         \
                    int a2 = 0;                                                                                         \
                    SUMS                                                                                                \
                    float s = e32_scale(sc[soff + row * srow + g * sgrp], sfmt);                                        \
                    float b = (mode == 1 || mode == 0 || mode == 4) ? e32_scale(bi[boff + row * brow + g * bgrp], sfmt) : 0.0f; \
                    term = fold32_term(mode, a0, a1, a2, s, b, sx[lane * groups + g], cx[lane * groups + g], xs[lane * groups + g]); \
                }                                                                                                       \
                terms[(rr * lanes + lane) * 32 + int(lid)] = term;                                                      \
            }                                                                                                           \
        }                                                                                                               \
        threadgroup_barrier(mem_flags::mem_threadgroup);                                                                \
        if (int(lid) < FQ_R * lanes) {                                                                                  \
            int cnt = groups - g0 < 32 ? groups - g0 : 32;                                                              \
            for (int k = 0; k < cnt; k++)                                                                               \
                e32_acc_push(acc, terms[int(lid) * 32 + k]);                                                            \
        }                                                                                                               \
        threadgroup_barrier(mem_flags::mem_threadgroup);                                                                \
    }                                                                                                                   \
    if (int(lid) < FQ_R * lanes)                                                                                        \
        out[int(gid) * FQ_R * lanes + int(lid)] = e32_acc_done(acc);

// MLX 4-bit (modes 0 and 1): `rb` bytes a row (multiple of 16), `gb` bytes a group of packed weights (multiple of 16);
// the group's columns are `2 * gb` wide, the low nibbles meet the first `gb` of them (type.bytes.24).
kernel void fold_u4i8(FQ_PARAMS, constant int &rb [[buffer(21)]], constant int &gb [[buffer(22)]], FQ_ARGS) {
    FQ_FOLD(
        device const uint *wp = (device const uint *)(w + ulong(row + r0) * ulong(rb) + ulong(g) * ulong(gb));,
        uint c0 = uint(g) * 2u * uint(gb);
        a0 = fq_u4i8(wp, x0, c0, uint(gb), uint(lanes), uint(lane));
        if (mode == 0) {
            a1 = fq_u4i8(wp, x1, c0, uint(gb), uint(lanes), uint(lane));
            a2 = fq_u4i8(wp, x2, c0, uint(gb), uint(lanes), uint(lane));
        }
    )
}

// Q4_0 (modes 2 and 3): `groups` blocks of 18 bytes a row; `sc` is the weight buffer (the scale is the block's first half).
kernel void fold_q4_0(FQ_PARAMS, FQ_ARGS) {
    FQ_FOLD(
        uint wv[4];
        if (g < groups) {
            device const ushort *wp = (device const ushort *)(w + (ulong(row + r0) * ulong(groups) + ulong(g)) * 18ul + 2ul);
            for (uint k = 0; k < 4u; k++)
                wv[k] = uint(wp[2u * k]) | (uint(wp[2u * k + 1u]) << 16);
        },
        a0 = fq_q40(wv, x0, uint(g), uint(lanes), uint(lane));
        if (mode == 2) {
            a1 = fq_q40(wv, x1, uint(g), uint(lanes), uint(lane));
            a2 = fq_q40(wv, x2, uint(g), uint(lanes), uint(lane));
        }
    )
}

// Q8_0 (modes 2 and 3): blocks of 34 bytes.
kernel void fold_q8_0(FQ_PARAMS, FQ_ARGS) {
    FQ_FOLD(
        uint wv[8];
        if (g < groups) {
            device const ushort *wp = (device const ushort *)(w + (ulong(row + r0) * ulong(groups) + ulong(g)) * 34ul + 2ul);
            for (uint k = 0; k < 8u; k++)
                wv[k] = uint(wp[2u * k]) | (uint(wp[2u * k + 1u]) << 16);
        },
        a0 = fq_q80(wv, x0, uint(g), uint(lanes), uint(lane));
        if (mode == 2) {
            a1 = fq_q80(wv, x1, uint(g), uint(lanes), uint(lane));
            a2 = fq_q80(wv, x2, uint(g), uint(lanes), uint(lane));
        }
    )
}

// Q4_K (mode 4): super-blocks of 144 bytes; `sc` and `bi` are the weight buffer (d and dmin are the block's first two halves).
// A round is 4 super-blocks: thread `t` does sub-block `t & 7` of block `g0 + t / 8` for each lane and keeps the two integer
// partials in `pa` and `pb`; then thread `u` (u < 4 * lanes) adds the 8 partials of (lane `u / 4`, block `u % 4`), exactly
// (they are integers), and forms the term. The terms are added by thread `l` in block order, as in FQ_FOLD.
kernel void fold_q4_k(FQ_PARAMS, FQ_ARGS) {
    if (lanes * FQ_R > FQ_NO)
        return;
    threadgroup int pa[32 * FQ_NO];
    threadgroup int pb[32 * FQ_NO];
    threadgroup float terms[4 * FQ_NO];
    E32Acc acc;
    e32_acc_init(acc);
    for (int g0 = 0; g0 < groups; g0 += 4) {
        int gt = g0 + int(lid) / 8;
        for (int rr = 0; rr < FQ_R; rr++) {
            int row = int(gid) * FQ_R + rr;
            uint ws[3];
            uint wq[8];
            if (gt < groups) {
                device const uint *wu = (device const uint *)(w + (ulong(row + r0) * ulong(groups) + ulong(gt)) * 144ul);
                uint j = uint(lid) & 7u;
                for (uint k = 0; k < 3u; k++)
                    ws[k] = wu[1u + k];
                for (uint k = 0; k < 8u; k++)
                    wq[k] = wu[4u + (j >> 1) * 8u + k];
            }
            for (int lane = 0; lane < lanes; lane++) {
                int pi = 0;
                int ps = 0;
                if (gt < groups)
                    fq_q4k_sub(ws, wq, x0, uint(gt), uint(lanes), uint(lane), uint(lid) & 7u, pi, ps);
                pa[(rr * lanes + lane) * 32 + int(lid)] = pi;
                pb[(rr * lanes + lane) * 32 + int(lid)] = ps;
            }
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (int u = int(lid); u < 4 * FQ_R * lanes; u += 32) {
            int rl = u / 4;
            int rr = rl / lanes;
            int lane = rl % lanes;
            int row = int(gid) * FQ_R + rr;
            int bk = u % 4;
            int g = g0 + bk;
            float term = 0.0f;
            if (g < groups) {
                int a0 = 0;
                int a1 = 0;
                for (int j = 0; j < 8; j++) {
                    a0 += pa[rl * 32 + bk * 8 + j];
                    a1 += pb[rl * 32 + bk * 8 + j];
                }
                float s = e32_scale(sc[soff + row * srow + g * sgrp], sfmt);
                float b = e32_scale(bi[boff + row * brow + g * bgrp], sfmt);
                term = fold32_term(mode, a0, a1, 0, s, b, sx[lane * groups + g], cx[lane * groups + g], xs[lane * groups + g]);
            }
            terms[rl * 4 + bk] = term;
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
        if (int(lid) < FQ_R * lanes) {
            int cnt = groups - g0 < 4 ? groups - g0 : 4;
            for (int k = 0; k < cnt; k++)
                e32_acc_push(acc, terms[int(lid) * 4 + k]);
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
    }
    if (int(lid) < FQ_R * lanes)
        out[int(gid) * FQ_R * lanes + int(lid)] = e32_acc_done(acc);
}
