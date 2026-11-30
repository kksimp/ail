// Fused integer dot and fold kernels of the f32 decode profile (std.gpu.27, ADR 1352): one threadgroup of 32 threads makes the
// finished `f32` of one (row, lane) from the weights and the quantised activations, with no integer sums in memory. Thread `t`
// of a round does the integer sum of group `g0 + t` exactly as the block kernels do (`block_u4i8`, `block_q4_0`, `block_q8_0`,
// `block_q4_k`), forms its term with `ft_term` (foldterm32.h) and thread 0 adds the 32 terms in group order, from 0.0f: the
// order of `fold_f32`, so the result equals `Ops32.fold` of the same sums, bit for bit.
// Buffers: 0 weights, 1 to 3 the activations of plane 0, 1 and 2 (`acts.block_i8`, `lanes` lanes; modes 1, 3 and 4 read only
// plane 0 and 0 and 2 need all three), 4 `sc`, 5 `bi` (the `Ops32.fold` scale buffers, read as 16-bit halves; for Q4_0, Q8_0 and
// Q4_K they are the weight buffer itself), 6 `sx`, 7 `cx`, 8 `xs` (`f32`, `lanes * groups`), 9 `out` (`rows * lanes` `f32`).
// Constants from 10: groups, lanes, mode, soff, srow, sgrp, boff, brow, bgrp, sfmt, r0, then `rb` and `gb` (u4i8: bytes of a
// row, bytes of a group; a multiple of 16 each) where the format has them. A thread group is one output: `row = idx / lanes`.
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
static inline int fq_q40(device const ushort *wp, device const uint *xt, uint block, uint lanes, uint lane) {
    short4 s = short4(0);
    uint xi = block * 8u * lanes + lane;
    for (uint k = 0; k < 4u; k++) {
        uint v = uint(wp[2u * k]) | (uint(wp[2u * k + 1u]) << 16);
        short4 xl = short4(as_type<char4>(xt[xi + k * lanes]));
        short4 xh = short4(as_type<char4>(xt[xi + (k + 4u) * lanes]));
        s += (short4(as_type<uchar4>(v & 0x0F0F0F0Fu)) - short4(8)) * xl + (short4(as_type<uchar4>((v >> 4) & 0x0F0F0F0Fu)) - short4(8)) * xh;
    }
    return int(s.x) + int(s.y) + int(s.z) + int(s.w);
}

// Q8_0 block `b`: the sum of w * x, in float (a block's products and sums stay below 2^24, so each is exact).
static inline int fq_q80(device const ushort *wp, device const uint *xt, uint block, uint lanes, uint lane) {
    float4 acc = float4(0.0f);
    uint xi = block * 8u * lanes + lane;
    for (uint k = 0; k < 8u; k++) {
        uint v = uint(wp[2u * k]) | (uint(wp[2u * k + 1u]) << 16);
        acc = fma(float4(as_type<char4>(v)), float4(as_type<char4>(xt[xi + k * lanes])), acc);
    }
    return int((acc.x + acc.y) + (acc.z + acc.w));
}

// Q4_K super-block `b` (144 bytes; 4-byte aligned): sumi and summs as in block_q4_k.
static inline void fq_q4k(device const uint *wu, device const uint *xt, uint block, uint lanes, uint lane, thread int &sumi, thread int &summs) {
    uint s0 = wu[1];
    uint s1 = wu[2];
    uint s2 = wu[3];
    uint xi = block * 64u * lanes + lane;
    sumi = 0;
    summs = 0;
    for (uint j = 0; j < 8u; j++) {
        uint shift = (j & 1u) * 4u;
        uint qo = 4u + (j >> 1) * 8u;
        short4 dt = short4(0);
        short4 xs = short4(0);
        for (uint k = 0; k < 8u; k++) {
            short4 x = short4(as_type<char4>(xt[xi + (j * 8u + k) * lanes]));
            xs += x;
            dt += short4(as_type<uchar4>((wu[qo + k] >> shift) & 0x0F0F0F0Fu)) * x;
        }
        uint a = j < 4u ? s0 : (j < 8u ? s1 : s2);
        int sc;
        int m;
        if (j < 4u) {
            sc = int((a >> (8u * (j & 3u))) & 63u);
            m = int((s1 >> (8u * (j & 3u))) & 63u);
        } else {
            uint lo = (s2 >> (8u * (j & 3u))) & 255u;
            uint hi = (s0 >> (8u * (j & 3u))) & 255u;
            uint mh = (s1 >> (8u * (j & 3u))) & 255u;
            sc = int((lo & 15u) | ((hi >> 6) << 4));
            m = int((lo >> 4) | ((mh >> 6) << 4));
        }
        sumi += sc * (int(dt.x) + int(dt.y) + int(dt.z) + int(dt.w));
        summs += m * (int(xs.x) + int(xs.y) + int(xs.z) + int(xs.w));
    }
}

#define FQ_PARAMS \
    device const uchar *w [[buffer(0)]], device const uint *x0 [[buffer(1)]], device const uint *x1 [[buffer(2)]], \
    device const uint *x2 [[buffer(3)]], device const ushort *sc [[buffer(4)]], device const ushort *bi [[buffer(5)]], \
    device const float *sx [[buffer(6)]], device const float *cx [[buffer(7)]], device const float *xs [[buffer(8)]], \
    device float *out [[buffer(9)]], constant int &groups [[buffer(10)]], constant int &lanes [[buffer(11)]], \
    constant int &mode [[buffer(12)]], constant int &soff [[buffer(13)]], constant int &srow [[buffer(14)]], \
    constant int &sgrp [[buffer(15)]], constant int &boff [[buffer(16)]], constant int &brow [[buffer(17)]], \
    constant int &bgrp [[buffer(18)]], constant int &sfmt [[buffer(19)]], constant int &r0 [[buffer(20)]]

// The group's `s` and `b` halves and `sx`, `cx`, `xs` of (row, lane, group g), then the term and the in-order add, shared by
// every kernel below: `V` and `V2` are the integers of the group, `PLANES` 1 or 3.
#define FQ_FOLD(SUMS)                                                                                                  \
    threadgroup float terms[32];                                                                                        \
    int idx = int(gid);                                                                                                 \
    int row = idx / lanes;                                                                                              \
    int lane = idx % lanes;                                                                                             \
    float acc = 0.0f;                                                                                                   \
    for (int g0 = 0; g0 < groups; g0 += 32) {                                                                           \
        int g = g0 + int(lid);                                                                                          \
        float term = 0.0f;                                                                                              \
        if (g < groups) {                                                                                               \
            long v = 0;                                                                                                 \
            long v2 = 0;                                                                                                \
            SUMS                                                                                                        \
            float s = ft_scale(sc[soff + row * srow + g * sgrp], sfmt);                                                 \
            float b = (mode == 1 || mode == 0 || mode == 4) ? ft_scale(bi[boff + row * brow + g * bgrp], sfmt) : 0.0f;  \
            term = ft_term(mode, s, b, sx[lane * groups + g], cx[lane * groups + g], xs[lane * groups + g], v, v2);     \
        }                                                                                                               \
        terms[lid] = term;                                                                                              \
        threadgroup_barrier(mem_flags::mem_threadgroup);                                                                \
        if (lid == 0) {                                                                                                 \
            int cnt = groups - g0 < 32 ? groups - g0 : 32;                                                              \
            for (int k = 0; k < cnt; k++)                                                                               \
                acc = acc + terms[k];                                                                                   \
        }                                                                                                               \
        threadgroup_barrier(mem_flags::mem_threadgroup);                                                                \
    }                                                                                                                   \
    if (lid == 0)                                                                                                       \
        out[idx] = acc;

// MLX 4-bit (modes 0 and 1): `rb` bytes a row (multiple of 16), `gb` bytes a group of packed weights (multiple of 16);
// the group's columns are `2 * gb` wide, the low nibbles meet the first `gb` of them (type.bytes.24).
kernel void fold_u4i8(FQ_PARAMS, constant int &rb [[buffer(21)]], constant int &gb [[buffer(22)]], FQ_ARGS) {
    FQ_FOLD(
        device const uint *wp = (device const uint *)(w + ulong(row + r0) * ulong(rb) + ulong(g) * ulong(gb));
        uint c0 = uint(g) * 2u * uint(gb);
        v = long(fq_u4i8(wp, x0, c0, uint(gb), uint(lanes), uint(lane)));
        if (mode == 0)
            v += 256 * long(fq_u4i8(wp, x1, c0, uint(gb), uint(lanes), uint(lane))) + 65536 * long(fq_u4i8(wp, x2, c0, uint(gb), uint(lanes), uint(lane)));
    )
}

// Q4_0 (modes 2 and 3): `groups` blocks of 18 bytes a row; `sc` is the weight buffer (the scale is the block's first half).
kernel void fold_q4_0(FQ_PARAMS, FQ_ARGS) {
    FQ_FOLD(
        device const ushort *wp = (device const ushort *)(w + (ulong(row + r0) * ulong(groups) + ulong(g)) * 18ul + 2ul);
        v = long(fq_q40(wp, x0, uint(g), uint(lanes), uint(lane)));
        if (mode == 2)
            v += 256 * long(fq_q40(wp, x1, uint(g), uint(lanes), uint(lane))) + 65536 * long(fq_q40(wp, x2, uint(g), uint(lanes), uint(lane)));
    )
}

// Q8_0 (modes 2 and 3): blocks of 34 bytes.
kernel void fold_q8_0(FQ_PARAMS, FQ_ARGS) {
    FQ_FOLD(
        device const ushort *wp = (device const ushort *)(w + (ulong(row + r0) * ulong(groups) + ulong(g)) * 34ul + 2ul);
        v = long(fq_q80(wp, x0, uint(g), uint(lanes), uint(lane)));
        if (mode == 2)
            v += 256 * long(fq_q80(wp, x1, uint(g), uint(lanes), uint(lane))) + 65536 * long(fq_q80(wp, x2, uint(g), uint(lanes), uint(lane)));
    )
}

// Q4_K (mode 4): super-blocks of 144 bytes; `sc` and `bi` are the weight buffer (d and dmin are the block's first two halves).
kernel void fold_q4_k(FQ_PARAMS, FQ_ARGS) {
    FQ_FOLD(
        device const uint *wu = (device const uint *)(w + (ulong(row + r0) * ulong(groups) + ulong(g)) * 144ul);
        int a;
        int c;
        fq_q4k(wu, x0, uint(g), uint(lanes), uint(lane), a, c);
        v = long(a);
        v2 = long(c);
    )
}
