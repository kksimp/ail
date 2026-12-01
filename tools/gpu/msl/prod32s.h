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
// `n` words from `p` into `d`, 16 or 8 bytes a load where `n` allows (a read of 16 bytes is the fast one on the M2).
static inline void p32s_load(thread uint *d, device const uint *p, int n) {
    if (n % 4 == 0) {
        for (int q = 0; q < n / 4; q++) {
            uint4 v = ((device const uint4 *)p)[q];
            d[4 * q] = v.x; d[4 * q + 1] = v.y; d[4 * q + 2] = v.z; d[4 * q + 3] = v.w;
        }
    } else if (n % 2 == 0) {
        for (int q = 0; q < n / 2; q++) {
            uint2 v = ((device const uint2 *)p)[q];
            d[2 * q] = v.x; d[2 * q + 1] = v.y;
        }
    } else {
        for (int q = 0; q < n; q++) d[q] = p[q];
    }
}
// The integer sum of `n` words of weights (8 nibbles each) against the low and the high activation bytes, computed as
// DOT 0 (16-bit lanes), 1 (32-bit lanes) or 2 (f32 lanes: every product and partial sum is an integer below 2^24, so
// exact). The same integer whichever.
static inline int p32s_dot(thread const uint *wv, thread const uint *lo, thread const uint *hi, int n, int dot) {
    if (dot == 0) {
        short4 s = short4(0);  // at most 8 words: 16 products of at most 1920 a lane
        for (int c = 0; c < n; c++)
            s += short4(as_type<uchar4>(wv[c] & 0x0F0F0F0Fu)) * short4(as_type<char4>(lo[c]))
               + short4(as_type<uchar4>((wv[c] >> 4) & 0x0F0F0F0Fu)) * short4(as_type<char4>(hi[c]));
        return int(s.x) + int(s.y) + int(s.z) + int(s.w);
    }
    if (dot == 1) {
        int4 s = int4(0);
        for (int c = 0; c < n; c++)
            s += int4(as_type<uchar4>(wv[c] & 0x0F0F0F0Fu)) * int4(as_type<char4>(lo[c]))
               + int4(as_type<uchar4>((wv[c] >> 4) & 0x0F0F0F0Fu)) * int4(as_type<char4>(hi[c]));
        return s.x + s.y + s.z + s.w;
    }
    float4 s = float4(0.0f);
    for (int c = 0; c < n; c++) {
        s = fma(float4(as_type<uchar4>(wv[c] & 0x0F0F0F0Fu)), float4(as_type<char4>(lo[c])), s);
        s = fma(float4(as_type<uchar4>((wv[c] >> 4) & 0x0F0F0F0Fu)), float4(as_type<char4>(hi[c])), s);
    }
    return int(s.x) + int(s.y) + int(s.z) + int(s.w);
}
#endif

// R rows a SIMD group, GW words a group (gb / 4), S lanes a group (1, 2 or 4: lane l of round k holds part (32k + l) % S
// of group (32k + l) / S, GW / S words), DOT the integer arithmetic of `p32s_dot`. With S lanes a group the parts' integer
// sums are added first (exact in any order), and the tree's levels inside a round go S lanes apart. The rounds' sums sit in
// one lane each, so the padded tree has at most 1024 / S groups: groups <= 512 with S 1 or 2, <= 256 with S 4.
#define PROD32S(NAME, R, GW, S, DOT)                                                                                    \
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
    const int NW = GW / S;                                                                                              \
    int row0 = (int(gid) * int(nsg) + int(sgi)) * R;                                                                    \
    if (row0 >= rows) return; /* the whole SIMD group leaves together */                                                \
    int p = 4;                                                                                                          \
    while (p < groups) p *= 2;                                                                                          \
    int lv = p < 32 / S ? p : 32 / S;   /* the levels inside a round: h < lv */                                        \
    int top = p / lv;                    /* rounds of the padded tree, a power of two */                                \
    int nr = (groups * S + 31) / 32;                                                                                    \
    int part = int(lane) % S;                                                                                           \
    float mine[R];                                                                                                      \
    for (int j = 0; j < R; j++) mine[j] = 0.0f;                                                                         \
    for (int k = 0; k < nr; k++) {                                                                                      \
        int g = (k * 32 + int(lane)) / S;                                                                               \
        bool live = g < groups;                                                                                         \
        int gc = live ? g : 0;                                                                                          \
        uint wv[R][NW];                                                                                                 \
        for (int j = 0; j < R; j++) {                                                                                   \
            int row = row0 + j < rows ? row0 + j : row0;                                                                \
            device const uint *wp = (device const uint *)(w + ulong(row + r0) * ulong(rb) + ulong(gc) * ulong(GW * 4)) + part * NW; \
            if (live && xp != 2) p32s_load(wv[j], wp, NW);                                                            \
            else for (int q = 0; q < NW; q++) wv[j][q] = 0u;                                                            \
        }                                                                                                               \
        uint c0 = uint(gc) * 2u * uint(GW) + uint(part * NW);                                                           \
        uint al[NW], ah[NW], bl[NW], bh[NW], cl[NW], ch[NW];                                                            \
        p32s_load(al, x0 + c0, NW);                                                                                     \
        p32s_load(ah, x0 + c0 + GW, NW);                                                                                \
        if (mode == 0) {                                                                                                \
            p32s_load(bl, x1 + c0, NW);                                                                                 \
            p32s_load(bh, x1 + c0 + GW, NW);                                                                            \
            p32s_load(cl, x2 + c0, NW);                                                                                 \
            p32s_load(ch, x2 + c0 + GW, NW);                                                                            \
        }                                                                                                               \
        float sxg = sx[gc];                                                                                             \
        float cxg = cx[gc];                                                                                             \
        float xsg = xs[gc];                                                                                             \
        for (int j = 0; j < R; j++) {                                                                                   \
            int row = row0 + j < rows ? row0 + j : row0;                                                                \
            int a0 = 0, a1 = 0, a2 = 0;                                                                                 \
            if (xp == 0) {                                                                                              \
                a0 = p32s_dot(wv[j], al, ah, NW, DOT);                                                                  \
                if (mode == 0) {                                                                                        \
                    a1 = p32s_dot(wv[j], bl, bh, NW, DOT);                                                              \
                    a2 = p32s_dot(wv[j], cl, ch, NW, DOT);                                                              \
                }                                                                                                       \
            }                                                                                                           \
            for (int h = 1; h < S; h *= 2) {                                                                            \
                a0 = a0 + P32S_DOWN(a0, h);                                                                             \
                a1 = a1 + P32S_DOWN(a1, h);                                                                             \
                a2 = a2 + P32S_DOWN(a2, h);                                                                             \
            }                                                                                                           \
            float term;                                                                                                 \
            if (xp == 3) {                                                                                              \
                uint f = 0u;                                                                                            \
                for (int q = 0; q < NW; q++) f ^= wv[j][q];                                                             \
                term = float(f);                                                                                        \
            } else {                                                                                                    \
                float s = e32_scale(sc[soff + row * srow + gc * sgrp], sfmt);                                           \
                float b = e32_scale(bi[boff + row * brow + gc * bgrp], sfmt);                                           \
                term = live ? p32s_term(mode, a0, a1, a2, s, b, sxg, cxg, xsg) : 0.0f;                                  \
            }                                                                                                           \
            for (int h = 1; h < lv; h *= 2) term = term + P32S_DOWN(term, h * S);                                       \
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
// The token's choices (std.gpu.21) and the variants tools/gpu/prod times: product32s_s{S}_d{DOT}_w{GW}, one row a group.
PROD32S(product32s_s1_d0_w8, 1, 8, 1, 0)
PROD32S(product32s_s2_d0_w8, 1, 8, 2, 0)
PROD32S(product32s_s4_d0_w8, 1, 8, 4, 0)
PROD32S(product32s_s1_d1_w8, 1, 8, 1, 1)
PROD32S(product32s_s2_d1_w8, 1, 8, 2, 1)
PROD32S(product32s_s4_d1_w8, 1, 8, 4, 1)
PROD32S(product32s_s1_d2_w8, 1, 8, 1, 2)
PROD32S(product32s_s2_d2_w8, 1, 8, 2, 2)
PROD32S(product32s_s4_d2_w8, 1, 8, 4, 2)
PROD32S(product32s_s1_d0_w4, 1, 4, 1, 0)
PROD32S(product32s_s2_d0_w4, 1, 4, 2, 0)
PROD32S(product32s_s4_d0_w4, 1, 4, 4, 0)
#endif
#endif
