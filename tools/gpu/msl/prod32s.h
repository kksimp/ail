// The one-token product of the f32 profile with one SIMD group of 32 threads for R rows (std.gpu.21): the bits of
// LAYER32_PRODUCT (the tree sum of std.gpu.42 over the row's `fold32_term`s), with no threadgroup memory and no barrier.
// Lane l forms the term of group 32 * k + l in round k (0.0f past the row's end), for R rows at once: the activation of
// the group is read once for the R rows, and the R rows' weights are all loaded before any is multiplied. The levels of
// the tree inside a round are SIMD shuffles (lane i adds lane i + h for h = 1, 2, .. 16: the pairs of the padded tree);
// lane k keeps round k's sum, and the levels above the rounds are shuffles too. Neighbouring lanes read neighbouring
// groups, so a round of a row is one contiguous run of 32 * gb bytes.
//   buffers   0 w, 1-3 x0 x1 x2 (digit planes), 4 sc, 5 bi, 6 sx, 7 cx, 8 xs, 9 out, 10 res (as LAYER32_PRODUCT)
//   constants 11 groups, 12 mode (0 three digits, 1 one), 13-18 soff srow sgrp boff brow bgrp, 19 sfmt, 20 r0, 21 rb,
//             22 rows, 23 has_res, 24 xp (0; timing probes with wrong numbers: 2 no weights read and no sums, 3 the
//             weights read and no sums or fold)
// GW is the words of a group's weights (gb / 4, a multiple of 4); groups is at most 512.
#ifndef PROD32S_H
#define PROD32S_H
#include "fold32.h"

// `fold32_term` for modes 0 and 1, with mode 1's integer converted from 32 bits: float(long(a0)) and float(a0) are the
// same rounding of the same integer, and the 64-bit conversion is not free on the GPU.
static inline float p32s_term(int mode, int a0, int a1, int a2, float s, float b, float sx, float cx, float xs) {
    if (mode == 1) return s * (sx * float(a0) + cx) + b * xs;
    return fold32_term(mode, a0, a1, a2, s, b, sx, cx, xs);
}

#ifdef __METAL_VERSION__
#define P32S_DOWN(v, h) simd_shuffle_down(v, ushort(h))
#define P32S_LANE(v, k) simd_shuffle(v, ushort(k))
#define P32S_SG_ARGS                                                                                                    \
    uint lane [[thread_index_in_simdgroup]], uint sgi [[simdgroup_index_in_threadgroup]],                             \
    uint nsg [[simdgroups_per_threadgroup]], uint gid [[threadgroup_position_in_grid]]
// The integer sum of one plane: 16 bytes of weights (32 nibbles) against the low and the high activation bytes.
static inline int p32s_dot4(uint4 wv, uint4 lo, uint4 hi) {
    short4 s = short4(0);
    for (int c = 0; c < 4; c++)
        s += short4(as_type<uchar4>(wv[c] & 0x0F0F0F0Fu)) * short4(as_type<char4>(lo[c]))
           + short4(as_type<uchar4>((wv[c] >> 4) & 0x0F0F0F0Fu)) * short4(as_type<char4>(hi[c]));
    return int(s.x) + int(s.y) + int(s.z) + int(s.w);
}
#endif

#define PROD32S(NAME, R, GW)                                                                                            \
kernel void NAME(                                                                                                       \
    device const uchar *w [[buffer(0)]],                                                                                \
    device const uint *x0 [[buffer(1)]],                                                                                \
    device const uint *x1 [[buffer(2)]],                                                                                \
    device const uint *x2 [[buffer(3)]],                                                                                \
    device const ushort *sc [[buffer(4)]],                                                                              \
    device const ushort *bi [[buffer(5)]],                                                                              \
    device const float *sx [[buffer(6)]],                                                                               \
    device const float *cx [[buffer(7)]],                                                                               \
    device const float *xs [[buffer(8)]],                                                                               \
    device float *out [[buffer(9)]],                                                                                    \
    device const float *res [[buffer(10)]],                                                                             \
    constant int &groups [[buffer(11)]],                                                                                \
    constant int &mode [[buffer(12)]],                                                                                  \
    constant int &soff [[buffer(13)]],                                                                                  \
    constant int &srow [[buffer(14)]],                                                                                  \
    constant int &sgrp [[buffer(15)]],                                                                                  \
    constant int &boff [[buffer(16)]],                                                                                  \
    constant int &brow [[buffer(17)]],                                                                                  \
    constant int &bgrp [[buffer(18)]],                                                                                  \
    constant int &sfmt [[buffer(19)]],                                                                                  \
    constant int &r0 [[buffer(20)]],                                                                                    \
    constant int &rb [[buffer(21)]],                                                                                    \
    constant int &rows [[buffer(22)]],                                                                                  \
    constant int &has_res [[buffer(23)]],                                                                               \
    constant int &xp [[buffer(24)]],                                                                                    \
    P32S_SG_ARGS)                                                                                                       \
{                                                                                                                       \
    int row0 = (int(gid) * int(nsg) + int(sgi)) * R;                                                                    \
    if (row0 >= rows) return; /* the whole SIMD group leaves together */                                                \
    int p = 4;                                                                                                          \
    while (p < groups) p *= 2;                                                                                          \
    int lv = p < 32 ? p : 32;   /* the levels inside a round: h < lv */                                                 \
    int top = p / lv;           /* rounds of the padded tree, a power of two */                                         \
    int nr = (groups + 31) / 32;                                                                                        \
    float mine[R];                                                                                                      \
    for (int j = 0; j < R; j++) mine[j] = 0.0f;                                                                         \
    for (int k = 0; k < nr; k++) {                                                                                      \
        int g = k * 32 + int(lane);                                                                                     \
        bool live = g < groups;                                                                                         \
        int gc = live ? g : 0;                                                                                          \
        uint4 wv[R][GW / 4];                                                                                            \
        for (int j = 0; j < R; j++) {                                                                                   \
            int row = row0 + j < rows ? row0 + j : row0;                                                                \
            device const uint4 *wp = (device const uint4 *)(w + ulong(row + r0) * ulong(rb) + ulong(gc) * ulong(GW * 4)); \
            for (int q = 0; q < GW / 4; q++) wv[j][q] = (live && xp != 2) ? wp[q] : uint4(0u);                         \
        }                                                                                                               \
        uint c0 = uint(gc) * 2u * uint(GW);                                                                             \
        device const uint4 *al = (device const uint4 *)(x0 + c0);                                                       \
        device const uint4 *bl = (device const uint4 *)(x1 + c0);                                                       \
        device const uint4 *cl = (device const uint4 *)(x2 + c0);                                                       \
        float sxg = sx[gc];                                                                                             \
        float cxg = cx[gc];                                                                                             \
        float xsg = xs[gc];                                                                                             \
        for (int j = 0; j < R; j++) {                                                                                   \
            int row = row0 + j < rows ? row0 + j : row0;                                                                \
            int a0 = 0, a1 = 0, a2 = 0;                                                                                 \
            if (xp == 0) {                                                                                              \
                for (int q = 0; q < GW / 4; q++) {                                                                      \
                    a0 += p32s_dot4(wv[j][q], al[q], al[GW / 4 + q]);                                                   \
                    if (mode == 0) {                                                                                    \
                        a1 += p32s_dot4(wv[j][q], bl[q], bl[GW / 4 + q]);                                               \
                        a2 += p32s_dot4(wv[j][q], cl[q], cl[GW / 4 + q]);                                               \
                    }                                                                                                   \
                }                                                                                                       \
            }                                                                                                           \
            float term;                                                                                                 \
            if (xp == 3) {                                                                                              \
                uint4 f = wv[j][0];                                                                                     \
                for (int q = 1; q < GW / 4; q++) f ^= wv[j][q];                                                         \
                term = float(f[0] ^ f[1] ^ f[2] ^ f[3]);                                                                \
            } else {                                                                                                    \
                float s = e32_scale(sc[soff + row * srow + gc * sgrp], sfmt);                                           \
                float b = e32_scale(bi[boff + row * brow + gc * bgrp], sfmt);                                           \
                term = live ? p32s_term(mode, a0, a1, a2, s, b, sxg, cxg, xsg) : 0.0f;                                  \
            }                                                                                                           \
            for (int h = 1; h < lv; h *= 2) term = term + P32S_DOWN(term, h);                                           \
            float rs = P32S_LANE(term, 0);                                                                              \
            if (int(lane) == k) mine[j] = rs;                                                                           \
        }                                                                                                               \
    }                                                                                                                   \
    for (int j = 0; j < R; j++) {                                                                                       \
        float v = mine[j];                                                                                              \
        for (int h = 1; h < top; h *= 2) v = v + P32S_DOWN(v, h);                                                       \
        int row = row0 + j;                                                                                             \
        if (lane == 0u && row < rows) out[row] = has_res != 0 ? res[row] + v : v;                                       \
    }                                                                                                                   \
}

#ifdef __METAL_VERSION__
PROD32S(product32s_r1_w8, 1, 8)
PROD32S(product32s_r2_w8, 2, 8)
PROD32S(product32s_r4_w8, 4, 8)
PROD32S(product32s_r1_w4, 1, 4)
PROD32S(product32s_r2_w4, 2, 4)
PROD32S(product32s_r4_w4, 4, 4)
#endif
#endif
