// The activation packing of a 4-bit product in the f32 profile (std.gpu.20, ADR 1369). Compiled after ops32.h (OPS_ARGS),
// as MSL and as C++ (tools/gpu/layer/replay.cpp). Every operation is one correctly rounded `f32` operation in the order
// of the CPU's expression, so the bits are the CPU's.

// ---- The inputs of a 4-bit product as integers: `pack_planes_f64` of layer.h with `f32` numbers. One thread a group of
// `group` inputs (a multiple of 16):
//   sa = |x[0]| + |x[1]| + ... in order; s = sa > 0 ? sa / lim : 1; sx[g] = s; xi[j] = round(x[j] * (1 / s))
//   xs[g] = x[0] + x[1] + ... in order
// `round` is to the nearest integer, halves away from zero; |xi| <= lim < 2^24, so the integer part and the fraction
// are exact. The digits and their layout are those of `pack_planes_f64`.
kernel void pack_planes_f32(
    device const float *x [[buffer(0)]],
    device uchar *xt [[buffer(1)]],
    device float *sx [[buffer(2)]],
    device float *xs [[buffer(3)]],
    constant int &group [[buffer(4)]],
    constant int &lim [[buffer(5)]],
    OPS_ARGS)
{
    int g0 = int(i) * group;
    float sa = 0.0f;
    float sum = 0.0f;
    for (int j = g0; j < g0 + group; j++) {
        float v = x[j];
        sa = sa + (v < 0.0f ? -v : v);
        sum = sum + v;
    }
    float s = sa > 0.0f ? sa / float(lim) : 1.0f;
    float inv = 1.0f / s;
    sx[i] = s;
    xs[i] = sum;
    int half_ = group / 2;
    for (int j = 0; j < group; j++) {
        float v = x[g0 + j] * inv;
        int xi = int(v);
        float d = v - float(xi);
        if (d >= 0.5f) xi = xi + 1;
        else if (d <= -0.5f) xi = xi - 1;
        int d0 = ((xi + 128) & 255) - 128;
        int r1 = (xi - d0) >> 8;
        int d1 = ((r1 + 128) & 255) - 128;
        int d2 = (r1 - d1) >> 8;
        int c = g0 + (j % 2) * half_ + j / 2;
        int at = (c / 4) * 16 + c % 4;
        xt[at] = uchar(d0 & 255);
        xt[at + 4] = uchar(d1 & 255);
        xt[at + 8] = uchar(d2 & 255);
        xt[at + 12] = uchar(0);
    }
}

// ---- Stacked products (std.gpu.21): the q, k and v products of a layer share their input, so they run as one product
// of `dim + 2 * w` rows whose output is q, then k, then v; gate and up likewise as `2 * n` rows. These two kernels read
// such an output in place of two buffers.

// `kv_append_f32` of ops32.h with the key at qkv[off ..] and the value at qkv[off + w ..].
kernel void kv_append_at_f32(
    device const float *qkv [[buffer(0)]],
    device ushort *kc [[buffer(1)]],
    device ushort *vc [[buffer(2)]],
    constant int &pos [[buffer(3)]],
    constant int &w [[buffer(4)]],
    constant int &off [[buffer(5)]],
    OPS_ARGS)
{
    kc[pos * w + int(i)] = as_type<ushort>(half(qkv[off + int(i)]));
    vc[pos * w + int(i)] = as_type<ushort>(half(qkv[off + w + int(i)]));
}

// `swiglu_f32` of ops32.h with the gate at gu[0 ..] and the up product at gu[n ..].
kernel void swiglu_at_f32(
    device const float *gu [[buffer(0)]],
    device float *out [[buffer(1)]],
    constant int &n [[buffer(2)]],
    OPS_ARGS)
{
    float gi = gu[i];
    out[i] = gi / (1.0f + e32_exp(-gi)) * gu[uint(n) + i];
}
