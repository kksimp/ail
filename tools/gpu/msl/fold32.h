// Shared pieces of the f32 decode profile (std.gpu.25, ADR 1369): everything a kernel needs to finish a row from integer sums
// or to normalise with the profile's bits. `ops32.h` (the separate ops) and any fused kernel (an integer dot that folds in
// registers, an RMSNorm that packs) include this one file, so the expressions exist once. `OPS32_FOLD_MSL` in
// std/gpu/decode.ail is this file with `pre32.h` in front: prepend it to a kernel string of your own.
#ifndef FOLD32_H
#define FOLD32_H
#include "pre32.h"

// Halves 16 partial sums, then the std.tensor.5 final two steps: ((s0 + s2) + (s1 + s3)).
static inline float e32_halve16(SF_THREAD float *s) {
    for (int l = 0; l < 8; l++) s[l] = s[l] + s[l + 8];
    for (int l = 0; l < 4; l++) s[l] = s[l] + s[l + 4];
    return (s[0] + s[2]) + (s[1] + s[3]);
}

// The tree sum of std.gpu.42 over t[0 .. n): the terms padded with 0.0f to P, the least power of two >= max(n, 4), then adjacent pairs
// added level by level, each add one rounded f32 operation (the bits of `rows_u4i8_f32`; any order of the same pairs gives them).
// Every thread of the threadgroup (`nt` threads, `lid` < nt, `nt` a power of two) calls these with the same arguments, after the
// barrier that follows the writes of their input, and all get the sum back; each returns with a barrier passed, so the scratch is free.
#ifndef E32_TREE_CAP
#define E32_TREE_CAP 512
#endif

// The levels of the tree over t[0 .. q), q a power of two, in threadgroup memory.
static inline float e32_levels(TG float *t, int q, uint lid, uint nt) {
    for (int h = 1; h < q; h *= 2) {
        for (int i = int(lid) * 2 * h; i < q; i += int(nt) * 2 * h) t[i] = t[i] + t[i + h];
        threadgroup_barrier(mem_flags::mem_threadgroup);
    }
    float r = t[0];
    threadgroup_barrier(mem_flags::mem_threadgroup);
    return r;
}

// Terms in threadgroup memory `t`, with room for P floats (n <= E32_TREE_CAP unless the caller sized `t` for more).
static inline float e32_tree(TG float *t, int n, uint lid, uint nt) {
    int p = 4;
    while (p < n) p *= 2;
    for (int i = n + int(lid); i < p; i += int(nt)) t[i] = 0.0f;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    return e32_levels(t, p, lid, nt);
}

// The sum of the subtree over x[lo .. lo + cnt) (cnt a power of two; the terms at n and after are 0.0f): a binary counter, so no
// scratch memory is needed however long the row.
#define E32_SUBTREE(NAME, SPACE)                                                                                         \
static inline float NAME(SPACE const float *x, int lo, int cnt, int n) {                                                \
    if (lo >= n) return 0.0f;                                                                                           \
    float stk[24];                                                                                                      \
    uint have = 0u;                                                                                                     \
    int top = 0;                                                                                                        \
    for (int c = cnt; c > 1; c /= 2) top++;                                                                             \
    for (int i = 0; i < cnt; i++) {                                                                                     \
        float v = lo + i < n ? x[lo + i] : 0.0f;                                                                        \
        int k = 0;                                                                                                      \
        while ((have & (1u << k)) != 0u) { v = stk[k] + v; have &= ~(1u << k); k++; }                                   \
        stk[k] = v;                                                                                                     \
        have |= 1u << k;                                                                                                \
    }                                                                                                                   \
    return stk[top];                                                                                                    \
}
E32_SUBTREE(e32_subtree_dev, device)
E32_SUBTREE(e32_subtree_tg, TG)

// The tree over terms that stay where they are (device or threadgroup memory `x`, n terms of any length): each thread sums a
// subtree of P / nt terms into `part` (nt floats), then `part` goes up the levels. Where P <= nt a thread holds one term.
#define E32_TREE_OF(NAME, SUB, SPACE)                                                                                    \
static inline float NAME(SPACE const float *x, int n, uint lid, uint nt, TG float *part) {                              \
    int p = 4;                                                                                                          \
    while (p < n) p *= 2;                                                                                               \
    int q = p < int(nt) ? p : int(nt);                                                                                  \
    int sz = p / q;                                                                                                     \
    if (int(lid) < q) part[lid] = SUB(x, int(lid) * sz, sz, n);                                                         \
    threadgroup_barrier(mem_flags::mem_threadgroup);                                                                    \
    return e32_levels(part, q, lid, nt);                                                                                \
}
E32_TREE_OF(e32_tree_dev, e32_subtree_dev, device)
E32_TREE_OF(e32_tree_tg, e32_subtree_tg, TG)

// A tree sum built as the terms come, for a thread that adds one row's terms in group order (std.gpu.42): a binary counter holds the
// partial sums of the full subtrees so far; `e32_acc_done` pads with 0.0f to the power of two (at least 4) and returns the sum. The
// same bits as `e32_tree` of the same terms; up to 2^12 terms.
struct E32Acc {
    float s0, s1, s2, s3, s4, s5, s6, s7, s8, s9, s10, s11;  // named, not an array: a dynamic index would live in slow stack memory
    int cnt;  // the set bits of cnt are the full subtrees held
};
static inline void e32_acc_init(SF_THREAD E32Acc &a) {
    a.cnt = 0;
}
#define E32_ACC_STEP(K)                                                                                                  \
    if (go) {                                                                                                           \
        if ((h & (1u << K)) != 0u) v = a.s##K + v;                                                                      \
        else { a.s##K = v; go = false; }                                                                                \
    }
static inline void e32_acc_push(SF_THREAD E32Acc &a, float v) {
    uint h = uint(a.cnt);
    bool go = true;
    E32_ACC_STEP(0) E32_ACC_STEP(1) E32_ACC_STEP(2) E32_ACC_STEP(3) E32_ACC_STEP(4) E32_ACC_STEP(5)
    E32_ACC_STEP(6) E32_ACC_STEP(7) E32_ACC_STEP(8) E32_ACC_STEP(9) E32_ACC_STEP(10) E32_ACC_STEP(11)
    a.cnt++;
}
static inline float e32_acc_done(SF_THREAD E32Acc &a) {
    while (a.cnt < 4 || (a.cnt & (a.cnt - 1)) != 0) e32_acc_push(a, 0.0f);
    int c = a.cnt;
    if (c == 4) return a.s2;
    if (c == 8) return a.s3;
    if (c == 16) return a.s4;
    if (c == 32) return a.s5;
    if (c == 64) return a.s6;
    if (c == 128) return a.s7;
    if (c == 256) return a.s8;
    if (c == 512) return a.s9;
    if (c == 1024) return a.s10;
    return a.s11;
}

// A scale or bias held as 16 bits: `sfmt` 0 is an f16, 1 a bf16.
static inline float e32_scale(ushort h, int sfmt) {
    return sfmt == 1 ? as_type<float>(uint(h) << 16) : float(as_type<half>(h));
}

// The term one group adds to its row's sum (std.gpu.25; `fold_f32` adds the terms of g = 0, 1, ... in order from 0.0f).
//   a0, a1, a2  the integer sums of the group: planes 0, 1, 2 (modes 0 and 2 read three, mode 4 two, modes 1 and 3 one)
//   s           the scale of (row, group), already `e32_scale`d; b the bias (modes 0, 1) or dmin (mode 4)
//   sx          the activation scale of (lane, group); cx the correction (modes 1, 3); xs the activation sum (modes 0, 1)
// mode 0: s * sx * v + b * xs, v = a0 + 256 * a1 + 65536 * a2      mode 1: s * (sx * v + cx) + b * xs, v = a0
// mode 2: s * sx * v, v as mode 0                                    mode 3: s * (sx * v + cx), v = a0
// mode 4: sx * (s * float(a0) - b * float(a1))
// `float(v)` rounds the integer to nearest even; every operation is one correctly rounded f32 operation, no fusing.
static inline float fold32_term(int mode, int a0, int a1, int a2, float s, float b, float sx, float cx, float xs) {
    if (mode == 4) return sx * (s * float(a0) - b * float(a1));
    long v = long(a0);
    if (mode == 0 || mode == 2) v += 256 * long(a1) + 65536 * long(a2);
    float fv = float(v);
    if (mode == 0) return s * sx * fv + b * xs;
    if (mode == 1) return s * (sx * fv + cx) + b * xs;
    if (mode == 2) return s * sx * fv;
    return s * (sx * fv + cx);
}

// The factor k = 1 / sqrt(ss / n + eps) of an RMSNorm over x[0..n) (std.gpu.25; `rms_f32` is y[j] = x[j] * k * w[j]); `ss` is
// the sum of squares in order (mode 0) or their tree sum (mode 1, std.gpu.42). Every thread of the threadgroup calls it
// with the same arguments and gets the same k; `nt` >= 16 is the threadgroup's size (a power of two), `sq` has room for n <= 4096
// floats (the tree pads inside it to the next power of two, so 4096 in all) and `part` for 17. A fused kernel calls it, then
// normalises its own elements: no separate dispatch, the same bits.
static inline float rms32_k(device const float *x, int n, float eps, int mode, uint lid, uint nt, TG float *sq, TG float *part) {
    for (int j = int(lid); j < n; j += int(nt)) sq[j] = x[j] * x[j];
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (mode == 1) return 1.0f / f32_sqrt(e32_tree(sq, n, lid, nt) / float(n) + eps);
    if (lid == 0) {
        float ss = 0.0f;
        for (int j = 0; j < n; j++) ss = ss + sq[j];
        part[16] = 1.0f / f32_sqrt(ss / float(n) + eps);
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    return part[16];
}
#endif
