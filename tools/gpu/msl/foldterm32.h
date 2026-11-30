// The f32 term of one group of a row fold (std.gpu.25 `Ops32.fold`, modes 0 to 4), as one definition for every kernel that
// folds: `fold_f32` in ops32.h writes the same expressions, and the fused kernels of fused32.h (std.gpu.27) call this one.
// Every `+ - *` is correctly rounded (no fused multiply-add: the pragma below, and the compile options of std.gpu.4 turn fast
// math off), so a term is the same `f32` bits on every device. `float(long)` rounds to nearest even.
#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#pragma METAL fp contract(off)
#endif

static inline float ft_scale(ushort h, int sfmt) {
    return sfmt == 1 ? as_type<float>(uint(h) << 16) : float(as_type<half>(h));
}

// mode 0: `s * sx * float(v) + b * xs` (MLX 4-bit, 3 planes); 1: `s * (sx * float(v) + cx) + b * xs` (1 plane); 2: `s * sx *
// float(v)` (Q4_0, Q8_0, 3 planes); 3: `s * (sx * float(v) + cx)` (1 plane); `v` is the integer of the group, the planes
// already combined as `v0 + 256 * v1 + 65536 * v2`. Mode 4 (Q4_K): `sx * (s * float(a) - b * float(c))` with `s` the group's
// `d`, `b` its `dmin`, `a` = sumi and `c` = summs (`v` is `a`, `v2` is `c`).
static inline float ft_term(int mode, float s, float b, float sxg, float cxg, float xsg, long v, long v2) {
    if (mode == 4) {
        float fa = float(v);
        float fb = float(v2);
        return sxg * (s * fa - b * fb);
    }
    float fv = float(v);
    if (mode == 0)
        return s * sxg * fv + b * xsg;
    if (mode == 1)
        return s * (sxg * fv + cxg) + b * xsg;
    if (mode == 2)
        return s * sxg * fv;
    return s * (sxg * fv + cxg);
}
