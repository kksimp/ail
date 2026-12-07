// Fused jobs of a prefill layer (std.gpu.51, ADR 1553): two jobs that run back to back in a `Prefiller`'s layer as one
// dispatch. Each element gets the operations of the two kernels in a row, in the same order and with the same rounding
// (`#pragma METAL fp contract(off)` from pre32.h), so the numbers are those of the two jobs; only a dispatch and a pass over
// memory go. `AIL_GPU_PREFILL_FUSE=0` runs the two jobs instead.
#include "fold32.h"

// ---- `add_f32` then `rms_tok_f32` (std.gpu.27): `s = a + b` for tokens `base ..` (`n` numbers a token, token-major), then the
// RMSNorm of `s` with the weights `w` into `y`, as `rms_tok_f32` with `x = s`. One threadgroup of 64 a token, each thread
// adding the numbers it then squares, so a thread reads back only what it wrote itself.
kernel void add_rms_tok_f32(
    device const float *a [[buffer(0)]],
    device const float *b [[buffer(1)]],
    device float *s [[buffer(2)]],
    device const float *w [[buffer(3)]],
    device float *y [[buffer(4)]],
    constant int &n [[buffer(5)]],
    constant int &eps_bits [[buffer(6)]],
    constant int &mode [[buffer(7)]],
    constant int &base [[buffer(8)]],
    OPS_ARGS)
{
    threadgroup float part[64];
    threadgroup float kk[1];
    int off = (base + int(gid)) * n;
    for (int j = int(lid); j < n; j += 64) {
        float v = a[off + j] + b[off + j];
        s[off + j] = v;
        y[off + j] = v * v;
    }
    threadgroup_barrier(mem_flags::mem_device);
    float tsum = mode == 1 ? e32_tree_dev(y + off, n, lid, 64, part) : 0.0f;
    if (lid == 0) {
        float ss = tsum;
        if (mode != 1) {
            ss = 0.0f;
            for (int j = 0; j < n; j++) ss = ss + y[off + j];
        }
        float m = ss / float(n) + as_type<float>(eps_bits);
        kk[0] = 1.0f / f32_sqrt(m);
    }
    threadgroup_barrier(mem_flags::mem_device);
    float k = kk[0];
    for (int j = int(lid); j < n; j += 64) y[off + j] = s[off + j] * k * w[j];
}

// ---- `rope_tok_f32` (std.gpu.30) then `kv_append_tok_f32` (std.gpu.31): RoPE of the first `heads` heads of each token's row
// of `stride` numbers in place, the heads from `nq` on being the keys (`w = (heads - nq) * hd` numbers, at `nq * hd`), the
// values `w` numbers after them. A thread that rotates a key pair also writes the two rotated keys as halves at position
// `pos0 + t` of `kc` and the two values of the same index to `vc`, as `kv_append_tok_f32` would from the rotated row. One
// thread a (token, head, pair).
kernel void rope_kv_tok_f32(
    device float *v [[buffer(0)]],
    device const float *cs [[buffer(1)]],
    device const float *sn [[buffer(2)]],
    device ushort *kc [[buffer(3)]],
    device ushort *vc [[buffer(4)]],
    constant int &hd [[buffer(5)]],
    constant int &stride [[buffer(6)]],
    constant int &heads [[buffer(7)]],
    constant int &nq [[buffer(8)]],
    constant int &pos0 [[buffer(9)]],
    OPS_ARGS)
{
    int half_ = hd / 2;
    int per = heads * half_;
    int t = int(i) / per;
    int r = int(i) % per;
    int h = r / half_;
    int k = r % half_;
    int b = t * stride + h * hd;
    float a = v[b + k];
    float c = v[b + k + half_];
    float lo = a * cs[t * half_ + k] - c * sn[t * half_ + k];
    float hi = c * cs[t * half_ + k] + a * sn[t * half_ + k];
    v[b + k] = lo;
    v[b + k + half_] = hi;
    if (h >= nq) {
        int w = (heads - nq) * hd;
        int e = (h - nq) * hd + k;
        int at = (pos0 + t) * w;
        int vb = t * stride + nq * hd + w;
        kc[at + e] = as_type<ushort>(half(lo));
        kc[at + e + half_] = as_type<ushort>(half(hi));
        vc[at + e] = as_type<ushort>(half(v[vb + e]));
        vc[at + e + half_] = as_type<ushort>(half(v[vb + e + half_]));
    }
}
