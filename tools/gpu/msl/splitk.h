// The sum of a split-K product's slabs (std.gpu.55): `gemm_c16` run as `nsplit` copies writes copy `ks`'s partial sums to
// slab `ks` of `part` (`ntok * ostride` numbers a slab, row `r` of token `t` at `t * ostride + obase + r`, the bias in slab 0).
// One thread a (token, row) of the `rows` rows from `obase`: `out` at the same index gets the slabs' sum, in slab order, plus
// `res` at that index where `has_res` (the residual of the layer, added here in place of a separate add).
#include <metal_stdlib>
using namespace metal;

kernel void splitk_sum(
    device const float *part [[buffer(0)]],
    device const float *res [[buffer(1)]],
    device float *out [[buffer(2)]],
    constant int &rows [[buffer(3)]],
    constant int &ntok [[buffer(4)]],
    constant int &ostride [[buffer(5)]],
    constant int &obase [[buffer(6)]],
    constant int &nsplit [[buffer(7)]],
    constant int &has_res [[buffer(8)]],
    uint i [[thread_position_in_grid]]) {
    if (int(i) >= rows * ntok) return;
    int t = int(i) / rows;
    int r = int(i) - t * rows;
    ulong at = ulong(t) * ulong(ostride) + ulong(obase + r);
    ulong slab = ulong(ntok) * ulong(ostride);
    float s = part[at];
    for (int k = 1; k < nsplit; k++) s = s + part[at + ulong(k) * slab];
    out[at] = has_res != 0 ? res[at] + s : s;
}
