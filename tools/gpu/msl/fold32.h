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
// the sum of squares in order (mode 0) or in the 16-lane order of `dot32` (mode 1). Every thread of the threadgroup calls it
// with the same arguments and gets the same k; `nt` >= 16 is the threadgroup's size, `sq` has room for n <= 4096 floats and
// `part` for 17. A fused kernel calls it, then normalises its own elements: no separate dispatch, the same bits.
static inline float rms32_k(device const float *x, int n, float eps, int mode, uint lid, uint nt, TG float *sq, TG float *part) {
    int body = (n / 16) * 16;
    for (int j = int(lid); j < n; j += int(nt)) sq[j] = x[j] * x[j];
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (mode == 1 && lid < 16) {
        float acc = 0.0f;
        for (int j = int(lid); j < body; j += 16) acc = acc + sq[j];
        part[lid] = acc;
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (lid == 0) {
        float ss;
        if (mode == 1) {
            float loc[16];
            for (int l = 0; l < 16; l++) loc[l] = part[l];
            ss = e32_halve16(loc);
            for (int j = body; j < n; j++) ss = ss + sq[j];
        } else {
            ss = 0.0f;
            for (int j = 0; j < n; j++) ss = ss + sq[j];
        }
        part[16] = 1.0f / f32_sqrt(ss / float(n) + eps);
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    return part[16];
}
#endif
