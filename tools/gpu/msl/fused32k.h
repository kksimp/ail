// Fused integer dot and fold kernels of the K formats (std.gpu.39; ADR 1375): Q6_K, Q5_K, Q3_K and Q2_K as `fold_q4_k` is for Q4_K
// (fused32.h): one threadgroup of 32 threads makes the `lanes` outputs of a row, one finished `f32` each, with no integer sums in
// memory. Every format folds with mode 4 of `fold32_term` (fold32.h): `a0` is the sum over a super-block of scale times dot (Q5_K,
// Q2_K: `sumi`, with `a1` = `summs`, the mins times the activation sums; Q6_K and Q3_K: the sum of the signed group scales times
// the group sums of `block_q6_k` / `block_q3_k`, with `a1` = 0), `s` the block's `d` and `b` its `dmin` (Q6_K and Q3_K: `b` is read
// from `bi` and multiplies zero, so pass the buffer and offsets of `d` for both). The integers are exact, so the result equals
// `fold_f32` (mode 4) of those sums bit for bit. `d` is the first half of a Q5_K block and the last two bytes of a Q6_K (208),
// Q3_K (108) and Q2_K (80, with `dmin` at 82) block: `soff`, `srow` and `sgrp` of `FoldScales` count 16-bit halves of the weight buffer.
// Buffers and constants are those of fused32.h (plane 0 of the activations only), which comes first (the generator and the test
// put it in front: it defines FQ_PARAMS and FQ_ARGS).

// Four bytes at the even byte offset `off` of a block, as one word (blocks start at even addresses; 210 and 110 are not multiples of 4,
// so the words are two 16-bit halves). The decoders below read 4 weights' bytes with one load instead of 4.
static inline uint fk_ld(device const uchar *b, uint off) {
    device const ushort *p = (device const ushort *)(b + off);
    return uint(p[0]) | (uint(p[1]) << 16);
}

// Byte `i` (0 to 3) of a word, as an int.
static inline int fk_by(uint v, uint i) {
    return int((v >> (8u * i)) & 255u);
}

// The 16 weights of Q6_K group `g` (16 columns; q - 32) of the block at `b` into `wv`: 16 low or high nibbles of `ql` and 16 pairs of `qh`.
static inline void fk_q6_w(device const uchar *b, uint g, thread int *wv) {
    uint n = g / 8u;
    uint quarter = (g % 8u) / 2u;
    uint lo = (g % 2u) * 16u;
    for (uint k = 0; k < 4u; k++) {
        uint ql = fk_ld(b, 64u * n + (quarter & 1u) * 32u + lo + 4u * k);
        uint qh = fk_ld(b, 128u + 32u * n + lo + 4u * k);
        uint nib = quarter < 2u ? (ql & 0x0F0F0F0Fu) : ((ql >> 4) & 0x0F0F0F0Fu);
        uint v = nib | (((qh >> (2u * quarter)) & 0x03030303u) << 4);
        for (uint i = 0; i < 4u; i++)
            wv[4u * k + i] = fk_by(v, i) - 32;
    }
}

// The 16 weights of Q3_K group `g` (the 3-bit value minus 4 where `hmask` is clear).
static inline void fk_q3_w(device const uchar *b, uint g, thread int *wv) {
    uint n = g / 8u;
    uint j = (g % 8u) / 2u;
    uint lo = (g % 2u) * 16u;
    for (uint k = 0; k < 4u; k++) {
        uint q = (fk_ld(b, 32u + 32u * n + lo + 4u * k) >> (2u * j)) & 0x03030303u;
        uint hm = (fk_ld(b, lo + 4u * k) >> (4u * n + j)) & 0x01010101u;
        for (uint i = 0; i < 4u; i++)
            wv[4u * k + i] = fk_by(q, i) - 4 + 4 * fk_by(hm, i);
    }
}

// The signed scale of Q3_K group `g` (ggml's kmask unpacking of the 12 scale bytes at 96, then minus 32).
static inline int fk_q3_scale(device const uchar *b, uint g) {
    uint low = uint(b[96u + (g & 7u)]);
    low = g < 8u ? (low & 15u) : (low >> 4);
    uint high = (uint(b[104u + (g & 3u)]) >> (2u * (g / 4u))) & 3u;
    return int(low | (high << 4)) - 32;
}

// The 16 weights of Q2_K group `g` (2 bits each).
static inline void fk_q2_w(device const uchar *b, uint g, thread int *wv) {
    uint n = g / 8u;
    uint j = (g % 8u) / 2u;
    uint lo = (g % 2u) * 16u;
    for (uint k = 0; k < 4u; k++) {
        uint q = (fk_ld(b, 16u + 32u * n + lo + 4u * k) >> (2u * j)) & 0x03030303u;
        for (uint i = 0; i < 4u; i++)
            wv[4u * k + i] = fk_by(q, i);
    }
}

// The 32 weights of Q5_K sub-block `j` (the 4-bit value plus 16 where its `qh` bit is set), and its scale and min as
// `get_scale_min_k4`.
static inline void fk_q5_w(device const uchar *b, uint j, thread int *wv, thread int &sc, thread int &mn) {
    device const uint *wu = (device const uint *)b;
    uint s0 = wu[1];
    uint s1 = wu[2];
    uint s2 = wu[3];
    uint jj = j / 2u;
    uint sub = j % 2u;
    for (uint k = 0; k < 8u; k++) {
        uint q = (wu[12u + 8u * jj + k] >> (4u * sub)) & 0x0F0F0F0Fu;
        uint h = ((wu[4u + k] >> (2u * jj + sub)) & 0x01010101u) << 4;
        uint v = q | h;
        for (uint i = 0; i < 4u; i++)
            wv[4u * k + i] = fk_by(v, i);
    }
    if (j < 4u) {
        sc = int((s0 >> (8u * (j & 3u))) & 63u);
        mn = int((s1 >> (8u * (j & 3u))) & 63u);
    } else {
        uint lo = (s2 >> (8u * (j & 3u))) & 255u;
        uint hi = (s0 >> (8u * (j & 3u))) & 255u;
        uint mh = (s1 >> (8u * (j & 3u))) & 255u;
        sc = int((lo & 15u) | ((hi >> 6) << 4));
        mn = int((lo >> 4) | ((mh >> 6) << 4));
    }
}

// `wv[0 .. 4 * nq)` against the activations of quads `q0 .. q0 + nq` of super-block `block` for `lane`: the dot, and the sum of
// the activations in `xsum` (the group's, for the mins).
static inline int fk_dot(thread const int *wv, device const uint *xt, uint block, uint lanes, uint lane, uint q0, uint nq, thread int &xsum) {
    uint xi = block * 64u * lanes + lane;
    int d = 0;
    int xsm = 0;
    for (uint k = 0; k < nq; k++) {
        char4 x = as_type<char4>(xt[xi + (q0 + k) * lanes]);
        d += wv[4u * k] * int(x.x) + wv[4u * k + 1u] * int(x.y) + wv[4u * k + 2u] * int(x.z) + wv[4u * k + 3u] * int(x.w);
        xsm += int(x.x) + int(x.y) + int(x.z) + int(x.w);
    }
    xsum = xsm;
    return d;
}

// A round is 4 super-blocks: thread `t` does part `t & 7` of block `g0 + t / 8`. PRE decodes its weights and scales once (into
// `wv` of 32 and the scalars `ka`, `kb`, `ma`, `mb`, from `b`, `gt` and `sub`); SUMS runs for each lane and sets `pi` and `ps`,
// kept in `pa` and `pb`. Thread `u` (u < 4 * lanes) adds the 8 partials of (lane `u / 4`, block `u % 4`), which is exact, and
// forms the term; thread `l` adds the terms of lane `l` in block order, as `fold_q4_k` does.
#define FK_FOLD(STRIDE, PRE, SUMS)                                                                                      \
    threadgroup int pa[32 * 16];                                                                                        \
    threadgroup int pb[32 * 16];                                                                                        \
    threadgroup float terms[4 * 16];                                                                                    \
    int row = int(gid);                                                                                                 \
    E32Acc acc;                                                                                                         \
    e32_acc_init(acc);                                                                                                  \
    for (int g0 = 0; g0 < groups; g0 += 4) {                                                                            \
        int gt = g0 + int(lid) / 8;                                                                                     \
        uint sub = uint(lid) & 7u;                                                                                      \
        int wv[32];                                                                                                     \
        int ka = 0;                                                                                                     \
        int kb = 0;                                                                                                     \
        int ma = 0;                                                                                                     \
        int mb = 0;                                                                                                     \
        device const uchar *b = w + (ulong(row + r0) * ulong(groups) + ulong(gt)) * STRIDE##ul;                         \
        if (gt < groups) {                                                                                              \
            PRE                                                                                                         \
        }                                                                                                               \
        for (int lane = 0; lane < lanes; lane++) {                                                                      \
            int pi = 0;                                                                                                 \
            int ps = 0;                                                                                                 \
            if (gt < groups) {                                                                                          \
                SUMS                                                                                                    \
            }                                                                                                           \
            pa[lane * 32 + int(lid)] = pi;                                                                              \
            pb[lane * 32 + int(lid)] = ps;                                                                              \
        }                                                                                                               \
        threadgroup_barrier(mem_flags::mem_threadgroup);                                                                \
        for (int u = int(lid); u < 4 * lanes; u += 32) {                                                                \
            int lane = u / 4;                                                                                           \
            int bk = u % 4;                                                                                             \
            int g = g0 + bk;                                                                                            \
            float term = 0.0f;                                                                                          \
            if (g < groups) {                                                                                           \
                int a0 = 0;                                                                                             \
                int a1 = 0;                                                                                             \
                for (int j = 0; j < 8; j++) {                                                                           \
                    a0 += pa[lane * 32 + bk * 8 + j];                                                                   \
                    a1 += pb[lane * 32 + bk * 8 + j];                                                                   \
                }                                                                                                       \
                float s = e32_scale(sc[soff + row * srow + g * sgrp], sfmt);                                            \
                float bb = e32_scale(bi[boff + row * brow + g * bgrp], sfmt);                                           \
                term = fold32_term(mode, a0, a1, 0, s, bb, sx[lane * groups + g], cx[lane * groups + g], xs[lane * groups + g]); \
            }                                                                                                           \
            terms[lane * 4 + bk] = term;                                                                                \
        }                                                                                                               \
        threadgroup_barrier(mem_flags::mem_threadgroup);                                                                \
        if (int(lid) < lanes) {                                                                                         \
            int cnt = groups - g0 < 4 ? groups - g0 : 4;                                                                \
            for (int k = 0; k < cnt; k++)                                                                               \
                e32_acc_push(acc, terms[int(lid) * 4 + k]);                                                             \
        }                                                                                                               \
        threadgroup_barrier(mem_flags::mem_threadgroup);                                                                \
    }                                                                                                                   \
    if (int(lid) < lanes)                                                                                               \
        out[row * lanes + int(lid)] = e32_acc_done(acc);

// Q6_K (210-byte blocks): thread `sub` does groups `2 * sub` and `2 * sub + 1` (weights in wv[0..32)); the scale of group g is the
// signed byte at 192 + g.
kernel void fold_q6_k(FQ_PARAMS, FQ_ARGS) {
    FK_FOLD(210,
        fk_q6_w(b, 2u * sub, wv);
        fk_q6_w(b, 2u * sub + 1u, wv + 16);
        ka = int(as_type<char>(b[192u + 2u * sub]));
        kb = int(as_type<char>(b[192u + 2u * sub + 1u]));,
        int xa;
        int xb;
        pi = ka * fk_dot(wv, x0, uint(gt), uint(lanes), uint(lane), 8u * sub, 4u, xa) + kb * fk_dot(wv + 16, x0, uint(gt), uint(lanes), uint(lane), 8u * sub + 4u, 4u, xb);
    )
}

// Q3_K (110-byte blocks): the same, with `fk_q3_scale`.
kernel void fold_q3_k(FQ_PARAMS, FQ_ARGS) {
    FK_FOLD(110,
        fk_q3_w(b, 2u * sub, wv);
        fk_q3_w(b, 2u * sub + 1u, wv + 16);
        ka = fk_q3_scale(b, 2u * sub);
        kb = fk_q3_scale(b, 2u * sub + 1u);,
        int xa;
        int xb;
        pi = ka * fk_dot(wv, x0, uint(gt), uint(lanes), uint(lane), 8u * sub, 4u, xa) + kb * fk_dot(wv + 16, x0, uint(gt), uint(lanes), uint(lane), 8u * sub + 4u, 4u, xb);
    )
}

// Q5_K (176-byte blocks): thread `sub` does sub-block `sub` (32 columns).
kernel void fold_q5_k(FQ_PARAMS, FQ_ARGS) {
    FK_FOLD(176,
        fk_q5_w(b, sub, wv, ka, ma);,
        int xsum;
        pi = ka * fk_dot(wv, x0, uint(gt), uint(lanes), uint(lane), 8u * sub, 8u, xsum);
        ps = ma * xsum;
    )
}

// Q2_K (84-byte blocks): thread `sub` does groups `2 * sub` and `2 * sub + 1`; the scale is the low nibble of byte g, the min the high.
kernel void fold_q2_k(FQ_PARAMS, FQ_ARGS) {
    FK_FOLD(84,
        fk_q2_w(b, 2u * sub, wv);
        fk_q2_w(b, 2u * sub + 1u, wv + 16);
        ka = int(uint(b[2u * sub]) & 15u);
        kb = int(uint(b[2u * sub + 1u]) & 15u);
        ma = int(uint(b[2u * sub]) >> 4);
        mb = int(uint(b[2u * sub + 1u]) >> 4);,
        int xa;
        int xb;
        pi = ka * fk_dot(wv, x0, uint(gt), uint(lanes), uint(lane), 8u * sub, 4u, xa) + kb * fk_dot(wv + 16, x0, uint(gt), uint(lanes), uint(lane), 8u * sub + 4u, 4u, xb);
        ps = ma * xa + mb * xb;
    )
}
