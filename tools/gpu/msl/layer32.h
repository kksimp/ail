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

// ---- Fused forms (std.gpu.21): the same expressions as the separate kernels, in fewer dispatches. A group has at most
// LAYER32_GROUP_MAX inputs here.
#define LAYER32_GROUP_MAX 64

// Packs the `group` numbers of `v` as group `gi` (see pack_planes_f32). `planes` 3: the three digits, 4 lanes (tw 4).
// `planes` 1: one digit from -127 to 127 and one lane (tw 1): s = m > 0 ? m / 127 : 1 with m the largest magnitude.
static inline void layer32_pack_group(
    SF_THREAD float *v, int gi, int group, int lim, int planes,
    device uchar *xt, device float *sx, device float *xs)
{
    int g0 = gi * group;
    float sa = 0.0f;
    float mx = 0.0f;
    float sum = 0.0f;
    for (int j = 0; j < group; j++) {
        float a = v[j] < 0.0f ? -v[j] : v[j];
        sa = sa + a;
        if (a > mx) mx = a;
        sum = sum + v[j];
    }
    float s;
    if (planes == 1) s = mx > 0.0f ? mx / 127.0f : 1.0f;
    else s = sa > 0.0f ? sa / float(lim) : 1.0f;
    float inv = 1.0f / s;
    sx[gi] = s;
    xs[gi] = sum;
    int half_ = group / 2;
    for (int j = 0; j < group; j++) {
        float y = v[j] * inv;
        int xi = int(y);
        float d = y - float(xi);
        if (d >= 0.5f) xi = xi + 1;
        else if (d <= -0.5f) xi = xi - 1;
        int c = g0 + (j % 2) * half_ + j / 2;
        if (planes == 1) {
            xt[c] = uchar(xi & 255);
        } else {
            int d0 = ((xi + 128) & 255) - 128;
            int r1 = (xi - d0) >> 8;
            int d1 = ((r1 + 128) & 255) - 128;
            int d2 = (r1 - d1) >> 8;
            int at = (c / 4) * 16 + c % 4;
            xt[at] = uchar(d0 & 255);
            xt[at + 4] = uchar(d1 & 255);
            xt[at + 8] = uchar(d2 & 255);
            xt[at + 12] = uchar(0);
        }
    }
}

// `rms_f32` (mode 0, the factor by `rms32_k` of fold32.h) and then the packing of its output, which is not stored. One
// threadgroup of 32; n <= 4096.
kernel void rms_pack_f32(
    device const float *x [[buffer(0)]],
    device const float *w [[buffer(1)]],
    device uchar *xt [[buffer(2)]],
    device float *sx [[buffer(3)]],
    device float *xs [[buffer(4)]],
    constant int &n [[buffer(5)]],
    constant int &eps_bits [[buffer(6)]],
    constant int &group [[buffer(7)]],
    constant int &lim [[buffer(8)]],
    constant int &planes [[buffer(9)]],
    OPS_ARGS)
{
    threadgroup float sq[4096];
    threadgroup float part[17];
    float k = rms32_k(x, n, as_type<float>(eps_bits), 0, lid, 32u, sq, part);
    for (int gi = int(lid); gi < n / group; gi += 32) {
        float v[LAYER32_GROUP_MAX];
        for (int j = 0; j < group; j++) v[j] = x[gi * group + j] * k * w[gi * group + j];
        layer32_pack_group(v, gi, group, lim, planes, xt, sx, xs);
    }
}

// `swiglu_at_f32` and then the packing of its output. One thread a group.
kernel void swiglu_pack_f32(
    device const float *gu [[buffer(0)]],
    device uchar *xt [[buffer(1)]],
    device float *sx [[buffer(2)]],
    device float *xs [[buffer(3)]],
    constant int &n [[buffer(4)]],
    constant int &group [[buffer(5)]],
    constant int &lim [[buffer(6)]],
    constant int &planes [[buffer(7)]],
    OPS_ARGS)
{
    float v[LAYER32_GROUP_MAX];
    for (int j = 0; j < group; j++) {
        float gi = gu[int(i) * group + j];
        v[j] = gi / (1.0f + e32_exp(-gi)) * gu[n + int(i) * group + j];
    }
    layer32_pack_group(v, int(i), group, lim, planes, xt, sx, xs);
}

// `attn_sum_f32` of ops32.h (the last pass of the attention) and then the packing of its output. One thread a group.
kernel void attn_sum_pack_f32(
    device const float *sc [[buffer(0)]],
    device uchar *xt [[buffer(1)]],
    device float *sx [[buffer(2)]],
    device float *xs [[buffer(3)]],
    constant int &n [[buffer(4)]],
    constant int &hd [[buffer(5)]],
    constant int &maxn [[buffer(6)]],
    constant int &group [[buffer(7)]],
    constant int &lim [[buffer(8)]],
    constant int &planes [[buffer(9)]],
    OPS_ARGS)
{
    float v[LAYER32_GROUP_MAX];
    int nb = (n + 15) / 16;
    int nbm = (maxn + 15) / 16;
    for (int j = 0; j < group; j++) {
        int a = int(i) * group + j;
        int f = a % hd;
        int h = a / hd;
        device const float *s = sc + h * (maxn + hd * nbm) + maxn + f * nbm;
        float o = 0.0f;
        for (int b = 0; b < nb; b++) o = o + s[b];
        v[j] = o;
    }
    layer32_pack_group(v, int(i), group, lim, planes, xt, sx, xs);
}

// The fold of a product's integer sums (mode 0 of fold_f32: a half-precision scale and bias a group of a row), one
// thread a row, then the row's bias and a residual where asked:
//   acc = 0 + (s * sx[g] * float(v) + b * xs[g]) for g in order; v the sum of the `planes` digits' sums
//   if has_bias: acc = acc + bias[row];   if has_res: acc = res[row] + acc;   out[row] = acc
kernel void fold_rows_f32(
    device const int *sums [[buffer(0)]],
    device const ushort *sc [[buffer(1)]],
    device const ushort *bi [[buffer(2)]],
    device const float *sx [[buffer(3)]],
    device const float *xs [[buffer(4)]],
    device const float *bias [[buffer(5)]],
    device const float *res [[buffer(6)]],
    device float *out [[buffer(7)]],
    constant int &groups [[buffer(8)]],
    constant int &tw [[buffer(9)]],
    constant int &planes [[buffer(10)]],
    constant int &has_bias [[buffer(11)]],
    constant int &has_res [[buffer(12)]],
    OPS_ARGS)
{
    int row = int(i);
    float acc = 0.0f;
    for (int g = 0; g < groups; g++) {
        int at = (row * groups + g) * tw;
        long v = long(sums[at]);
        if (planes == 3) v += 256 * long(sums[at + 1]) + 65536 * long(sums[at + 2]);
        float s = e32_f16(sc[row * groups + g]);
        float b = e32_f16(bi[row * groups + g]);
        float term = s * sx[g] * float(v) + b * xs[g];
        acc = acc + term;
    }
    if (has_bias != 0) acc = acc + bias[row];
    if (has_res != 0) acc = res[row] + acc;
    out[row] = acc;
}

// `rope_f32` over the q of a stacked q, k, v output (in place), and `rope_kv_f32` of ops32.h over its k and v: the
// rotated key and the value go to position `pos` of the caches as halves; the k and v in `qkv` are left as they were.
// Thread i is pair i % (hd / 2) of head i / (hd / 2); heads 0 .. nh are q's, the nkv after them the keys'.
kernel void rope_qkv_f32(
    device float *qkv [[buffer(0)]],
    device const float *cs [[buffer(1)]],
    device const float *sn [[buffer(2)]],
    device ushort *kc [[buffer(3)]],
    device ushort *vc [[buffer(4)]],
    constant int &hd [[buffer(5)]],
    constant int &pos [[buffer(6)]],
    constant int &nh [[buffer(7)]],
    constant int &w [[buffer(8)]],
    OPS_ARGS)
{
    int half_ = hd / 2;
    int h = int(i) / half_;
    int j = int(i) % half_;
    int b = h * hd;
    float a = qkv[b + j];
    float c = qkv[b + j + half_];
    float r0 = a * cs[j] - c * sn[j];
    float r1 = c * cs[j] + a * sn[j];
    if (h < nh) {
        qkv[b + j] = r0;
        qkv[b + j + half_] = r1;
    } else {
        int kb = b - nh * hd;
        kc[pos * w + kb + j] = as_type<ushort>(half(r0));
        kc[pos * w + kb + j + half_] = as_type<ushort>(half(r1));
        vc[pos * w + kb + j] = as_type<ushort>(half(qkv[b + w + j]));
        vc[pos * w + kb + j + half_] = as_type<ushort>(half(qkv[b + w + j + half_]));
    }
}
