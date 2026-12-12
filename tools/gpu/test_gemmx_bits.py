"""Checks the bits of gemm_mx's fused epilogues (std.gpu.55, tools/gpu/test_gemmx.sh): MX_GLU's outputs are `swiglu_tok_f32`
(prefill32.h, with `e32_exp` of ops32.h) of the plain kernel's gate and up sums, in f32 with every operation rounded and no
fused multiply-add, and with MX_OH that rounded to half; MX_RES's are `add_f32` of `res` and the plain kernel's outputs.
Usage: test_gemmx_bits.py DIR NTOK ROWS (DIR holding the dumps plain2, plain1, glu, gluh, res of test_gemmx.cpp)."""
import sys
import numpy as np

f = np.float32


def e32_exp(x):
    if x != x:
        return x
    if x >= f(88.0):
        return f(np.inf)
    if x < f(-87.0):
        return f(0.0)
    fx = np.floor(f(x * f(1.44269504088896341)) + f(0.5))
    r = f(x - f(fx * f(0.693359375)))
    r = f(r - f(fx * f(-2.12194440e-4)))
    z = f(r * r)
    y = f(1.9875691500e-4)
    for c in (1.3981999507e-3, 8.3334519073e-3, 4.1665795894e-2, 1.6666665459e-1, 5.0000001201e-1):
        y = f(f(y * r) + f(c))
    y = f(f(f(y * z) + r) + f(1.0))
    return f(y * np.ldexp(f(1.0), int(fx)).astype(f))


def load(path, n):
    a = np.fromfile(path, dtype=f)
    return a[:n], a[n:]


d, ntok, rows = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
p2, _ = load(f"{d}/plain2", ntok * 2 * rows)
p1, res1 = load(f"{d}/plain1", ntok * rows)
glu, _ = load(f"{d}/glu", ntok * rows)
gluh, _ = load(f"{d}/gluh", ntok * rows)
res, resv = load(f"{d}/res", ntok * rows)
bad = 0
for t in range(ntok):
    for r in range(rows):
        g, u = p2[t * 2 * rows + r], p2[t * 2 * rows + rows + r]
        want = f(f(g / f(f(1.0) + e32_exp(f(-g)))) * u)
        got = glu[t * rows + r]
        if want.tobytes() != got.tobytes():
            bad += 1
        if f(np.float16(want)).tobytes() != gluh[t * rows + r].tobytes():
            bad += 1
        i = t * rows + r
        if f(resv[i] + p1[i]).tobytes() != res[i].tobytes():
            bad += 1
assert (res1 == resv).all(), "the same res in both runs"
print(f"gemm_mx fused epilogues: {3 * ntok * rows} outputs, {bad} with other bits than the separate passes")
sys.exit(1 if bad else 0)
