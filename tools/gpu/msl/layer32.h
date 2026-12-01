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

// ---- Fused forms (std.gpu.21): the same expressions as the separate kernels, in fewer dispatches. A group has from 16
// to LAYER32_GROUP_MAX inputs here.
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

// The packing with a threadgroup a group (`group` threads, thread `lid` is input `lid` of group `gid`): every thread
// brings its own number V, thread 0 adds the group's magnitudes and numbers in order and takes the scale, then every
// thread writes its own digits. Measured on an M2, a GPU thread that walks a group alone costs more than the whole
// group at once; only the sums the CPU's order fixes are left to one thread. The numbers are those of
// layer32_pack_group; the digits go to a buffer a plane (`x0`, `x1`, `x2`: `block_i8` of one lane, the layout the fused
// products of fused32.h read), one byte an input, a group's even inputs before its odd ones. `planes` 1 writes `x0` only and also `cx[g] = mid * (xs[g] - sx[g] * float(sum of the group's digits))` (std.gpu.44): what the digits' rounding took
// from the group, given back at the middle weight `mid` (7.5 for 4-bit MLX), the correction of mode 1 of `fold32_term`.
#define LAYER32_PACK_TG(V) \
    threadgroup float tv[LAYER32_GROUP_MAX]; \
    threadgroup float tinv[1]; \
    threadgroup int txi[LAYER32_GROUP_MAX]; \
    int gi = int(gid); \
    int j = int(lid); \
    float mine = (V); \
    tv[j] = mine; \
    threadgroup_barrier(mem_flags::mem_threadgroup); \
    if (j == 0) { \
        float sa = 0.0f; \
        float mx = 0.0f; \
        float sum = 0.0f; \
        for (int t = 0; t < group; t++) { \
            float a = tv[t] < 0.0f ? -tv[t] : tv[t]; \
            sa = sa + a; \
            if (a > mx) mx = a; \
            sum = sum + tv[t]; \
        } \
        float s; \
        if (planes == 1) s = mx > 0.0f ? mx / 127.0f : 1.0f; \
        else s = sa > 0.0f ? sa / float(lim) : 1.0f; \
        sx[gi] = s; \
        xs[gi] = sum; \
        tinv[0] = 1.0f / s; \
    } \
    threadgroup_barrier(mem_flags::mem_threadgroup); \
    { \
        float y = mine * tinv[0]; \
        int xi = int(y); \
        float d = y - float(xi); \
        if (d >= 0.5f) xi = xi + 1; \
        else if (d <= -0.5f) xi = xi - 1; \
        txi[j] = xi; \
        int c = gi * group + (j % 2) * (group / 2) + j / 2; \
        int d0 = ((xi + 128) & 255) - 128; \
        x0[c] = uchar(d0 & 255); \
        if (planes == 3) { \
            int r1 = (xi - d0) >> 8; \
            int d1 = ((r1 + 128) & 255) - 128; \
            int d2 = (r1 - d1) >> 8; \
            x1[c] = uchar(d1 & 255); \
            x2[c] = uchar(d2 & 255); \
        } \
    } \
    if (planes == 1) { \
        threadgroup_barrier(mem_flags::mem_threadgroup); \
        if (j == 0) { \
            int si = 0; \
            for (int t = 0; t < group; t++) si += txi[t]; \
            cx[gi] = as_type<float>(mid_bits) * (xs[gi] - sx[gi] * float(si)); \
        } \
    }

// `rms_f32` (mode 0 or 1) and then the packing of its output, which is not stored. A threadgroup of `group` threads a
// group (`group` >= 16); each takes the factor by `rms32_k` of fold32.h over the whole vector (n <= 4096) and packs its
// own group.
kernel void rms_pack_f32(
    device const float *x [[buffer(0)]],
    device const float *w [[buffer(1)]],
    device uchar *x0 [[buffer(2)]],
    device uchar *x1 [[buffer(3)]],
    device uchar *x2 [[buffer(4)]],
    device float *sx [[buffer(5)]],
    device float *xs [[buffer(6)]],
    device float *cx [[buffer(7)]],
    constant int &n [[buffer(8)]],
    constant int &eps_bits [[buffer(9)]],
    constant int &mode [[buffer(10)]],
    constant int &group [[buffer(11)]],
    constant int &lim [[buffer(12)]],
    constant int &planes [[buffer(13)]],
    constant int &mid_bits [[buffer(14)]],
    OPS_ARGS)
{
    threadgroup float sq[4096];
    threadgroup float part[17];
    float k = rms32_k(x, n, as_type<float>(eps_bits), mode, lid, uint(group), sq, part);
    LAYER32_PACK_TG(x[i] * k * w[i])
}

// `swiglu_at_f32` and then the packing of its output. A threadgroup of `group` threads a group.
kernel void swiglu_pack_f32(
    device const float *gu [[buffer(0)]],
    device uchar *x0 [[buffer(1)]],
    device uchar *x1 [[buffer(2)]],
    device uchar *x2 [[buffer(3)]],
    device float *sx [[buffer(4)]],
    device float *xs [[buffer(5)]],
    device float *cx [[buffer(6)]],
    constant int &n [[buffer(7)]],
    constant int &group [[buffer(8)]],
    constant int &lim [[buffer(9)]],
    constant int &planes [[buffer(10)]],
    constant int &mid_bits [[buffer(11)]],
    OPS_ARGS)
{
    float g0 = gu[i];
    LAYER32_PACK_TG(g0 / (1.0f + e32_exp(-g0)) * gu[uint(n) + i])
}

// `attn_sum_f32` of ops32.h (the last pass of the attention) and then the packing of its output. A threadgroup of
// `group` threads a group.
static inline float layer32_attn_sum(device const float *sc, int a, int n, int hd, int maxn) {
    int nb = (n + 15) / 16;
    int nbm = (maxn + 15) / 16;
    int f = a % hd;
    int h = a / hd;
    device const float *s = sc + h * (maxn + hd * nbm) + maxn + f * nbm;
    float o = 0.0f;
    for (int b = 0; b < nb; b++) o = o + s[b];
    return o;
}

kernel void attn_sum_pack_f32(
    device const float *sc [[buffer(0)]],
    device uchar *x0 [[buffer(1)]],
    device uchar *x1 [[buffer(2)]],
    device uchar *x2 [[buffer(3)]],
    device float *sx [[buffer(4)]],
    device float *xs [[buffer(5)]],
    device float *cx [[buffer(6)]],
    constant int &n [[buffer(7)]],
    constant int &hd [[buffer(8)]],
    constant int &maxn [[buffer(9)]],
    constant int &group [[buffer(10)]],
    constant int &lim [[buffer(11)]],
    constant int &planes [[buffer(12)]],
    constant int &mid_bits [[buffer(13)]],
    OPS_ARGS)
{
    LAYER32_PACK_TG(layer32_attn_sum(sc, int(i), n, hd, maxn))
}

// The fold of a product's integer sums (mode 0 of fold_f32: a half-precision scale and bias a group of a row), then the
// row's bias and a residual where asked. One threadgroup of 32 a row, as fold_f32: the 32 threads take 32 groups'
// terms (`fold32_term`), thread 0 adds them in order.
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
    threadgroup float terms[E32_TREE_CAP];
    int row = int(gid);
    for (int g = int(lid); g < groups; g += 32) {
        int at = (row * groups + g) * tw;
        int a1 = planes == 3 ? sums[at + 1] : 0;
        int a2 = planes == 3 ? sums[at + 2] : 0;
        float s = e32_scale(sc[row * groups + g], 0);
        float b = e32_scale(bi[row * groups + g], 0);
        float term = fold32_term(0, sums[at], a1, a2, s, b, sx[g], 0.0f, xs[g]);
        terms[g] = term;
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float acc = e32_tree(terms, groups, lid, 32);
    if (lid == 0) {
        if (has_bias != 0) acc = acc + bias[row];
        if (has_res != 0) acc = res[row] + acc;
        out[row] = acc;
    }
}

// `rope_f32` over the q of a stacked q, k, v output (in place), and `rope_kv_f32` of ops32.h over its k and v: the
// rotated key and the value go to position `pos` of the caches as halves; the k and v in `qkv` are left as they were.
// Thread i is pair i % (hd / 2) of head i / (hd / 2); heads 0 .. nh are q's, the nkv after them the keys'. With
// `has_bias`, `bias[r]` is first added to every number read (`add_f32` of the product's bias), and q is stored with it.
kernel void rope_qkv_f32(
    device float *qkv [[buffer(0)]],
    device const float *cs [[buffer(1)]],
    device const float *sn [[buffer(2)]],
    device ushort *kc [[buffer(3)]],
    device ushort *vc [[buffer(4)]],
    device const float *bias [[buffer(5)]],
    constant int &hd [[buffer(6)]],
    constant int &pos [[buffer(7)]],
    constant int &nh [[buffer(8)]],
    constant int &w [[buffer(9)]],
    constant int &has_bias [[buffer(10)]],
    OPS_ARGS)
{
    int half_ = hd / 2;
    int h = int(i) / half_;
    int j = int(i) % half_;
    int b = h * hd;
    float a = qkv[b + j];
    float c = qkv[b + j + half_];
    if (has_bias != 0) {
        a = a + bias[b + j];
        c = c + bias[b + j + half_];
    }
    float r0 = a * cs[j] - c * sn[j];
    float r1 = c * cs[j] + a * sn[j];
    if (h < nh) {
        qkv[b + j] = r0;
        qkv[b + j + half_] = r1;
    } else {
        int kb = b - nh * hd;
        float v0 = qkv[b + w + j];
        float v1 = qkv[b + w + j + half_];
        if (has_bias != 0) {
            v0 = v0 + bias[b + w + j];
            v1 = v1 + bias[b + w + j + half_];
        }
        kc[pos * w + kb + j] = as_type<ushort>(half(r0));
        kc[pos * w + kb + j + half_] = as_type<ushort>(half(r1));
        vc[pos * w + kb + j] = as_type<ushort>(half(v0));
        vc[pos * w + kb + j + half_] = as_type<ushort>(half(v1));
    }
}

// `attn_softmax_f32` of ops32.h with the sum of the weights in the 16-lane order of `dot32` (std.gpu.21): the sum is
// `dot32` of the `exp32` values and ones, so no thread adds `n` numbers alone. The rest is that kernel. A threadgroup
// of 64 threads is one head.
kernel void attn_softmax16_f32(
    device float *sc [[buffer(0)]],
    constant int &n [[buffer(1)]],
    constant int &hd [[buffer(2)]],
    constant int &maxn [[buffer(3)]],
    OPS_ARGS)
{
    threadgroup float red[64];
    device float *s = sc + int(gid) * (maxn + hd * ((maxn + 15) / 16));
    float mx = -1.0e30f;
    for (int t = int(lid); t < n; t += 64) if (s[t] > mx) mx = s[t];
    red[lid] = mx;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (lid == 0) {
        for (int l = 1; l < 64; l++) if (red[l] > mx) mx = red[l];
        red[0] = mx;
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    mx = red[0];
    for (int t = int(lid); t < n; t += 64) s[t] = e32_exp(s[t] - mx);
    threadgroup_barrier(mem_flags::mem_device);
    float sum = e32_tree_dev(s, n, lid, 64, red);
    for (int t = int(lid); t < n; t += 64) s[t] = s[t] / sum;
}

// `attn_blocks_f32` of ops32.h for four outputs (std.gpu.21): outputs f .. f + 3 of block j of head h, written to the block
// sums of `s` (the head's scratch). The weights of the block are read once for the four, and the threads next to each other
// read the same 16 rows of the value cache. Every lane is that kernel's expression, so the bits are its bits (on Metal the
// four lanes are one `float4`; the C++ replay does them one by one).
static inline void layer32_blocks4(
    device const ushort *vc, device float *s, int n, int nkv, int kvh, int hd, int maxn, int f, int j)
{
    int nbm = (maxn + 15) / 16;
#ifdef __METAL_VERSION__
    float4 part[16];
    for (int l = 0; l < 16; l++) {
        int t = j * 16 + l;
        float4 term = float4(0.0f);
        if (t < n) {
            device const ushort *vp = vc + (t * nkv + kvh) * hd + f;
            float4 v = float4(e32_f16(vp[0]), e32_f16(vp[1]), e32_f16(vp[2]), e32_f16(vp[3]));
            term = s[t] * v;
        }
        part[l] = float4(0.0f) + term;
    }
    for (int l = 0; l < 8; l++) part[l] = part[l] + part[l + 8];
    for (int l = 0; l < 4; l++) part[l] = part[l] + part[l + 4];
    float4 r = (part[0] + part[2]) + (part[1] + part[3]);
    s[maxn + f * nbm + j] = r.x;
    s[maxn + (f + 1) * nbm + j] = r.y;
    s[maxn + (f + 2) * nbm + j] = r.z;
    s[maxn + (f + 3) * nbm + j] = r.w;
#else
    for (int c = 0; c < 4; c++) {
        float part[16];
        for (int l = 0; l < 16; l++) {
            int t = j * 16 + l;
            float wv = t < n ? s[t] : 0.0f;
            part[l] = 0.0f + wv * (t < n ? e32_f16(vc[(t * nkv + kvh) * hd + f + c]) : 0.0f);
        }
        s[maxn + (f + c) * nbm + j] = e32_halve16(part);
    }
#endif
}

#ifdef __METAL_VERSION__
// `attn_blocks_f32` of ops32.h with four outputs a thread (std.gpu.21): thread i is outputs f4 * 4 .. f4 * 4 + 3
// (f4 = i % (hd / 4)) of block j = (i / (hd / 4)) % nb of head i / (hd / 4 * nb). `hd` is a multiple of 4.
kernel void attn_blocks4_f32(
    device const ushort *vc [[buffer(0)]],
    device float *sc [[buffer(1)]],
    constant int &n [[buffer(2)]],
    constant int &nkv [[buffer(3)]],
    constant int &rep [[buffer(4)]],
    constant int &hd [[buffer(5)]],
    constant int &maxn [[buffer(6)]],
    uint i [[thread_position_in_grid]])
{
    int nb = (n + 15) / 16;
    int q4 = hd / 4;
    int f = (int(i) % q4) * 4;
    int j = (int(i) / q4) % nb;
    int h = int(i) / (q4 * nb);
    int nbm = (maxn + 15) / 16;
    layer32_blocks4(vc, sc + h * (maxn + hd * nbm), n, nkv, h / rep, hd, maxn, f, j);
}
#endif

// The three jobs after the scores of the attention in one (std.gpu.21): `attn_softmax16_f32`, `attn_blocks4_f32` and
// `attn_sum_pack_f32`, a threadgroup of LAYER32_POST_T threads a head. Every stage is the kernel it replaces, in the same
// order of operations, with a device barrier between the stages (a head's scratch is read only by its own threadgroup), so the
// bits are those of the three jobs. `hd` is a multiple of 4 and of `group`, at most LAYER32_POST_T; `group` from 16 to
// LAYER32_GROUP_MAX.
#define LAYER32_POST_T 256
static inline void layer32_post(
    device float *sc, device const ushort *vc, device uchar *x0, device uchar *x1, device uchar *x2,
    device float *sx, device float *xs, device float *cx,
    int n, int nkv, int rep, int hd, int maxn, int group, int lim, int planes, int mid_bits,
    uint lid, uint gid, TG float *red, TG float *tv, TG float *tinv, TG int *txi)
{
    int h = int(gid);
    int nbm = (maxn + 15) / 16;
    int nb = (n + 15) / 16;
    device float *s = sc + h * (maxn + hd * nbm);
    // the weights (attn_softmax16_f32)
    float mx = -1.0e30f;
    for (int t = int(lid); t < n; t += LAYER32_POST_T) if (s[t] > mx) mx = s[t];
    red[lid] = mx;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (lid == 0) {
        for (int l = 1; l < LAYER32_POST_T; l++) if (red[l] > mx) mx = red[l];
        red[0] = mx;
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    mx = red[0];
    threadgroup_barrier(mem_flags::mem_threadgroup);
    for (int t = int(lid); t < n; t += LAYER32_POST_T) s[t] = e32_exp(s[t] - mx);
    threadgroup_barrier(mem_flags::mem_device);
    float sum = e32_tree_dev(s, n, lid, LAYER32_POST_T, red);
    for (int t = int(lid); t < n; t += LAYER32_POST_T) s[t] = s[t] / sum;
    threadgroup_barrier(mem_flags::mem_device);
    // the block sums (attn_blocks4_f32)
    int q4 = hd / 4;
    for (int ii = int(lid); ii < q4 * nb; ii += LAYER32_POST_T)
        layer32_blocks4(vc, s, n, nkv, h / rep, hd, maxn, (ii % q4) * 4, ii / q4);
    threadgroup_barrier(mem_flags::mem_device);
    // the sum over the blocks and the packing (attn_sum_pack_f32): thread j of group gl of the head's groups
    int j = int(lid) % group;
    int gl = int(lid) / group;
    int gi = h * (hd / group) + gl;
    bool on = int(lid) < hd;
    float mine = on ? layer32_attn_sum(sc, h * hd + int(lid), n, hd, maxn) : 0.0f;
    tv[lid] = mine;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (on && j == 0) {
        float sa = 0.0f;
        float mxa = 0.0f;
        float sm = 0.0f;
        for (int t = 0; t < group; t++) {
            float v = tv[gl * group + t];
            float a = v < 0.0f ? -v : v;
            sa = sa + a;
            if (a > mxa) mxa = a;
            sm = sm + v;
        }
        float sc_ = planes == 1 ? (mxa > 0.0f ? mxa / 127.0f : 1.0f) : (sa > 0.0f ? sa / float(lim) : 1.0f);
        sx[gi] = sc_;
        xs[gi] = sm;
        tinv[gl] = 1.0f / sc_;
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (on) {
        float y = mine * tinv[gl];
        int xi = int(y);
        float d = y - float(xi);
        if (d >= 0.5f) xi = xi + 1;
        else if (d <= -0.5f) xi = xi - 1;
        txi[lid] = xi;
        int c = gi * group + (j % 2) * (group / 2) + j / 2;
        int d0 = ((xi + 128) & 255) - 128;
        x0[c] = uchar(d0 & 255);
        if (planes == 3) {
            int r1 = (xi - d0) >> 8;
            int d1 = ((r1 + 128) & 255) - 128;
            int d2 = (r1 - d1) >> 8;
            x1[c] = uchar(d1 & 255);
            x2[c] = uchar(d2 & 255);
        }
    }
    if (planes == 1) {
        threadgroup_barrier(mem_flags::mem_threadgroup);
        if (on && j == 0) {
            int si = 0;
            for (int t = 0; t < group; t++) si += txi[gl * group + t];
            cx[gi] = as_type<float>(mid_bits) * (xs[gi] - sx[gi] * float(si));
        }
    }
}


kernel void attn_post_f32(
    device float *sc [[buffer(0)]],
    device const ushort *vc [[buffer(1)]],
    device uchar *x0 [[buffer(2)]],
    device uchar *x1 [[buffer(3)]],
    device uchar *x2 [[buffer(4)]],
    device float *sx [[buffer(5)]],
    device float *xs [[buffer(6)]],
    device float *cx [[buffer(7)]],
    constant int &n [[buffer(8)]],
    constant int &nkv [[buffer(9)]],
    constant int &rep [[buffer(10)]],
    constant int &hd [[buffer(11)]],
    constant int &maxn [[buffer(12)]],
    constant int &group [[buffer(13)]],
    constant int &lim [[buffer(14)]],
    constant int &planes [[buffer(15)]],
    constant int &mid_bits [[buffer(16)]],
    OPS_ARGS)
{
    threadgroup float red[LAYER32_POST_T];
    threadgroup float tv[LAYER32_POST_T];
    threadgroup float tinv[LAYER32_POST_T / 16];
    threadgroup int txi[LAYER32_POST_T];
    layer32_post(sc, vc, x0, x1, x2, sx, xs, cx, n, nkv, rep, hd, maxn, group, lim, planes, mid_bits, lid, gid, red, tv, tinv, txi);
}

// `rope_qkv_f32`, `attn_scores_f32` and `attn_post_f32` in one job (std.gpu.52), a threadgroup of LAYER32_POST_T threads a head.
// Every thread rotates the head's q into threadgroup memory and the new key into a half-rounded copy (the number the cache
// holds), so the scores of position `pos` read it from there and no thread waits for another's cache write; the threadgroup of
// the first query head of each key head writes the key and the value into the caches. The scores are those of
// attn_scores_f32 (16 lanes a position, `e32_halve16`, the tail, the scale). `qkv` is left as the product wrote it.
kernel void attn_all_f32(
    device const float *qkv [[buffer(0)]],
    device const float *cs [[buffer(1)]],
    device const float *sn [[buffer(2)]],
    device ushort *kc [[buffer(3)]],
    device ushort *vc [[buffer(4)]],
    device const float *bias [[buffer(5)]],
    device float *sc [[buffer(6)]],
    device uchar *x0 [[buffer(7)]],
    device uchar *x1 [[buffer(8)]],
    device uchar *x2 [[buffer(9)]],
    device float *sx [[buffer(10)]],
    device float *xs [[buffer(11)]],
    device float *cx [[buffer(12)]],
    constant int &hd [[buffer(13)]],
    constant int &pos [[buffer(14)]],
    constant int &nh [[buffer(15)]],
    constant int &nkv [[buffer(16)]],
    constant int &maxn [[buffer(17)]],
    constant int &group [[buffer(18)]],
    constant int &lim [[buffer(19)]],
    constant int &planes [[buffer(20)]],
    constant int &mid_bits [[buffer(21)]],
    constant int &has_bias [[buffer(22)]],
    constant int &scale_bits [[buffer(23)]],
    OPS_ARGS)
{
    threadgroup float red[LAYER32_POST_T];
    threadgroup float tv[LAYER32_POST_T];
    threadgroup float tinv[LAYER32_POST_T / 16];
    threadgroup int txi[LAYER32_POST_T];
    threadgroup float tq[LAYER32_POST_T];
    threadgroup float tk[LAYER32_POST_T];
    int h = int(gid);
    int rep = nh / nkv;
    int kvh = h / rep;
    int n = pos + 1;
    int w = nkv * hd;
    int half_ = hd / 2;
    int nbm = (maxn + 15) / 16;
    // q of head h, rotated (rope_qkv_f32), and the new key of its key head, rotated and rounded to a half
    if (int(lid) < half_) {
        int j = int(lid);
        int b = h * hd;
        float a = qkv[b + j];
        float c = qkv[b + j + half_];
        if (has_bias != 0) {
            a = a + bias[b + j];
            c = c + bias[b + j + half_];
        }
        tq[j] = a * cs[j] - c * sn[j];
        tq[j + half_] = c * cs[j] + a * sn[j];
        int kb = nh * hd + kvh * hd;
        float ka = qkv[kb + j];
        float kcc = qkv[kb + j + half_];
        float v0 = qkv[kb + w + j];
        float v1 = qkv[kb + w + j + half_];
        if (has_bias != 0) {
            ka = ka + bias[kb + j];
            kcc = kcc + bias[kb + j + half_];
            v0 = v0 + bias[kb + w + j];
            v1 = v1 + bias[kb + w + j + half_];
        }
        float r0 = ka * cs[j] - kcc * sn[j];
        float r1 = kcc * cs[j] + ka * sn[j];
        ushort h0 = as_type<ushort>(half(r0));
        ushort h1 = as_type<ushort>(half(r1));
        tk[j] = e32_f16(h0);
        tk[j + half_] = e32_f16(h1);
        if (h % rep == 0) {
            int cb = pos * w + kvh * hd;
            kc[cb + j] = h0;
            kc[cb + j + half_] = h1;
            vc[cb + j] = as_type<ushort>(half(v0));
            vc[cb + j + half_] = as_type<ushort>(half(v1));
        }
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    // the scores, 16 positions a pass (attn_scores_f32)
    device float *s = sc + h * (maxn + hd * nbm);
    int body = (hd / 16) * 16;
    int l = int(lid) % 16;
    for (int t0 = 0; t0 < n; t0 += LAYER32_POST_T / 16) {
        int t = t0 + int(lid) / 16;
        float acc = 0.0f;
        if (t < n) {
            device const ushort *kp = kc + (t * nkv + kvh) * hd;
            for (int j = l; j < body; j += 16) acc = acc + tq[j] * (t == pos ? tk[j] : e32_f16(kp[j]));
        }
        red[lid] = acc;
        threadgroup_barrier(mem_flags::mem_threadgroup);
        if (l == 0 && t < n) {
            float p[16];
            for (int k = 0; k < 16; k++) p[k] = red[int(lid) + k];
            float r = body > 0 ? e32_halve16(p) : 0.0f;
            device const ushort *kp = kc + (t * nkv + kvh) * hd;
            for (int j = body; j < hd; j++) r = r + tq[j] * (t == pos ? tk[j] : e32_f16(kp[j]));
            s[t] = r * as_type<float>(scale_bits);
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
    }
    threadgroup_barrier(mem_flags::mem_device);
    layer32_post(sc, vc, x0, x1, x2, sx, xs, cx, n, nkv, rep, hd, maxn, group, lim, planes, mid_bits, lid, gid, red, tv, tinv, txi);
}

#ifdef __METAL_VERSION__
// The integer sum of one group of packed 4-bit weights (`gw` words at `wp`, a multiple of 4) against its activation
// bytes (the words at `xt`: the low nibbles' first, then the high nibbles'): `block_u4i8`'s sum, exact in any order.
// Everything is read 16 bytes at a time: on the M2 a kernel that only reads gets 83 GB/s that way and 36 with 4-byte
// reads (ADR 1369). The pointers are 16-byte aligned (`rb` and `gb` are multiples of 16).
static inline int layer32_u4i8(device const uint *wp, device const uint *xt, uint gw) {
    device const uint4 *w4 = (device const uint4 *)wp;
    device const uint4 *xl = (device const uint4 *)xt;
    device const uint4 *xh = (device const uint4 *)(xt + gw);
    int total = 0;
    for (uint q = 0; q < gw / 4u; q++) {
        uint4 wv = w4[q];
        uint4 lo = xl[q];
        uint4 hi = xh[q];
        short4 s = short4(0);
        for (int c = 0; c < 4; c++)
            s += short4(as_type<uchar4>(wv[c] & 0x0F0F0F0Fu)) * short4(as_type<char4>(lo[c]))
               + short4(as_type<uchar4>((wv[c] >> 4) & 0x0F0F0F0Fu)) * short4(as_type<char4>(hi[c]));
        total += int(s.x) + int(s.y) + int(s.z) + int(s.w);
    }
    return total;
}

// `layer32_u4i8` for the three digit planes at once: the weights are read once.
static inline int3 layer32_u4i8x3(device const uint *wp, device const uint *xa, device const uint *xb, device const uint *xc, uint gw) {
    device const uint4 *w4 = (device const uint4 *)wp;
    device const uint4 *al = (device const uint4 *)xa;
    device const uint4 *ah = (device const uint4 *)(xa + gw);
    device const uint4 *bl = (device const uint4 *)xb;
    device const uint4 *bh = (device const uint4 *)(xb + gw);
    device const uint4 *cl = (device const uint4 *)xc;
    device const uint4 *ch = (device const uint4 *)(xc + gw);
    int3 total = int3(0);
    for (uint q = 0; q < gw / 4u; q++) {
        uint4 wv = w4[q];
        uint4 a0 = al[q];
        uint4 a1 = ah[q];
        uint4 b0 = bl[q];
        uint4 b1 = bh[q];
        uint4 c0 = cl[q];
        uint4 c1 = ch[q];
        short4 sa = short4(0);
        short4 sb = short4(0);
        short4 sc = short4(0);
        for (int c = 0; c < 4; c++) {
            short4 lo = short4(as_type<uchar4>(wv[c] & 0x0F0F0F0Fu));
            short4 hi = short4(as_type<uchar4>((wv[c] >> 4) & 0x0F0F0F0Fu));
            sa += lo * short4(as_type<char4>(a0[c])) + hi * short4(as_type<char4>(a1[c]));
            sb += lo * short4(as_type<char4>(b0[c])) + hi * short4(as_type<char4>(b1[c]));
            sc += lo * short4(as_type<char4>(c0[c])) + hi * short4(as_type<char4>(c1[c]));
        }
        total += int3(int(sa.x) + int(sa.y) + int(sa.z) + int(sa.w), int(sb.x) + int(sb.y) + int(sb.z) + int(sb.w),
                      int(sc.x) + int(sc.y) + int(sc.z) + int(sc.w));
    }
    return total;
}
#endif  // __METAL_VERSION__ (the product macro below is plain code; tools/gpu/test_product32.cpp instantiates it)

// A one-token product with its fold (std.gpu.21): `fold_u4i8` of fused32.h for one lane, with the layout of the threads
// a choice of the caller. A threadgroup is `rpt` rows of `tpr` threads: thread `lid` is thread `lid % tpr` of row
// `gid * rpt + lid / tpr`, and forms the terms of a run of ceil(groups / tpr) groups with `fold32_term`. The row's first
// thread adds them in group order from 0.0f, so the bits are `fold_u4i8`'s whatever the layout. Buffers and the first
// 13 constants are `fold_u4i8`'s (lanes is 1). The kernel is compiled once for each size of the threadgroup's memory
// (`_c32` to `_c512`: room for `rpt * groups` terms): on the M2 the time of a dispatch grows with the memory its
// threadgroups declare (ADR 1369), so a job takes the smallest that fits. `xp` is 0; 1 and 2 are timing experiments
// with wrong numbers (1: the terms are not added, 2: the weights are not read).
// With `rounds` a thread does one group of each round of `tpr` groups, and the row's first thread adds a round's terms
// before the next (the layout of `fold_u4i8`, which is the faster one for a row of many groups); the memory is then
// `rpt * tpr` terms.
// Without rounds and with `tpr` a power of two from 4 up to `groups`, the threads of a row add the terms together: each sums an aligned
// subtree of the padded tree (`e32_subtree_tg`), then the row's first thread adds the `tpr` partial sums: the same tree, the same bits.
// With `tpr` 1 and no rounds a thread does its whole row and adds the terms as it makes them: nothing is shared and
// there is no barrier, whatever `rpt` is (the threadgroup is then only a way to fill the GPU's groups of 32 threads).
// Buffer 10 is `res`: with `has_res` the output is `res[row] + sum` (`add_f32` of the residual), else it is not read.
#define LAYER32_PRODUCT(NAME, CAP)                                                                                      \
kernel void NAME(                                                                                                       \
    device const uchar *w [[buffer(0)]],                                                                                \
    device const uint *x0 [[buffer(1)]],                                                                                \
    device const uint *x1 [[buffer(2)]],                                                                                \
    device const uint *x2 [[buffer(3)]],                                                                                \
    device const ushort *sc [[buffer(4)]],                                                                              \
    device const ushort *bi [[buffer(5)]],                                                                              \
    device const float *sx [[buffer(6)]],                                                                               \
    device const float *cx [[buffer(7)]],                                                                               \
    device const float *xs [[buffer(8)]],                                                                               \
    device float *out [[buffer(9)]],                                                                                    \
    device const float *res [[buffer(10)]],                                                                             \
    constant int &groups [[buffer(11)]],                                                                                \
    constant int &lanes [[buffer(12)]],                                                                                 \
    constant int &mode [[buffer(13)]],                                                                                  \
    constant int &soff [[buffer(14)]],                                                                                  \
    constant int &srow [[buffer(15)]],                                                                                  \
    constant int &sgrp [[buffer(16)]],                                                                                  \
    constant int &boff [[buffer(17)]],                                                                                  \
    constant int &brow [[buffer(18)]],                                                                                  \
    constant int &bgrp [[buffer(19)]],                                                                                  \
    constant int &sfmt [[buffer(20)]],                                                                                  \
    constant int &r0 [[buffer(21)]],                                                                                    \
    constant int &rb [[buffer(22)]],                                                                                    \
    constant int &gb [[buffer(23)]],                                                                                    \
    constant int &tpr [[buffer(24)]],                                                                                   \
    constant int &rpt [[buffer(25)]],                                                                                   \
    constant int &rows [[buffer(26)]],                                                                                  \
    constant int &xp [[buffer(27)]],                                                                                    \
    constant int &has_res [[buffer(28)]],                                                                               \
    constant int &rounds [[buffer(29)]],                                                                                \
    uint lid [[thread_position_in_threadgroup]],                                                                        \
    uint gid [[threadgroup_position_in_grid]])                                                                          \
{                                                                                                                       \
    threadgroup float terms[CAP];                                                                                       \
    int rl = int(lid) / tpr;                                                                                            \
    int t = int(lid) % tpr;                                                                                             \
    int row = int(gid) * rpt + rl;                                                                                      \
    bool live = row < rows;                                                                                             \
    uint gw = uint(gb) / 4u;                                                                                            \
    int span = rounds != 0 ? tpr : groups;                                                                              \
    int nr = rounds != 0 ? (groups + tpr - 1) / tpr : 1;                                                                \
    int run = rounds != 0 ? 1 : (groups + tpr - 1) / tpr;                                                               \
    bool alone = tpr == 1 && rounds == 0;                                                                               \
    E32Acc acc;                                                                                                         \
    e32_acc_init(acc);                                                                                                  \
    int cp = 4;                                                                                                         \
    while (cp < groups) cp *= 2;                                                                                        \
    bool coop = rounds == 0 && xp == 0 && tpr >= 4 && (tpr & (tpr - 1)) == 0 && groups >= tpr && cp >= tpr;            \
    int csz = cp / tpr;                                                                                                 \
    float coop_total = 0.0f;                                                                                            \
    for (int r = 0; r < nr; r++) {                                                                                      \
        int base = r * span;                                                                                            \
        int lim = base + span < groups ? base + span : groups;                                                          \
        int ga = base + t * run;                                                                                        \
        int gz = ga + run < lim ? ga + run : lim;                                                                       \
        for (int g = ga; g < gz && live; g++) {                                                                         \
            device const uint *wp = (device const uint *)(w + ulong(row + r0) * ulong(rb) + ulong(g) * ulong(gb));      \
            uint c0 = uint(g) * 2u * gw;                                                                                \
            int a0 = 0;                                                                                                 \
            int a1 = 0;                                                                                                 \
            int a2 = 0;                                                                                                 \
            if (xp != 2) {                                                                                              \
                if (mode == 0) {                                                                                        \
                    int3 a = layer32_u4i8x3(wp, x0 + c0, x1 + c0, x2 + c0, gw);                                         \
                    a0 = a.x;                                                                                           \
                    a1 = a.y;                                                                                           \
                    a2 = a.z;                                                                                           \
                } else {                                                                                                \
                    a0 = layer32_u4i8(wp, x0 + c0, gw);                                                                 \
                }                                                                                                       \
            }                                                                                                           \
            float s = e32_scale(sc[soff + row * srow + g * sgrp], sfmt);                                                \
            float b = e32_scale(bi[boff + row * brow + g * bgrp], sfmt);                                                \
            float term = fold32_term(mode, a0, a1, a2, s, b, sx[g], cx[g], xs[g]);                                      \
            if (alone)                                                                                                  \
                e32_acc_push(acc, term);                                                                                \
            else                                                                                                        \
                terms[rl * span + g - base] = term;                                                                     \
        }                                                                                                               \
        if (alone)                                                                                                      \
            break;                                                                                                      \
        threadgroup_barrier(mem_flags::mem_threadgroup);                                                                \
        if (coop) {                                                                                                     \
            float part = live ? e32_subtree_tg(terms + rl * span, t * csz, csz, groups) : 0.0f;                         \
            threadgroup_barrier(mem_flags::mem_threadgroup);                                                            \
            if (live) terms[rl * span + t] = part;                                                                      \
            threadgroup_barrier(mem_flags::mem_threadgroup);                                                            \
            if (t == 0 && live) {                                                                                       \
                E32Acc a2;                                                                                              \
                e32_acc_init(a2);                                                                                       \
                for (int k = 0; k < tpr; k++) e32_acc_push(a2, terms[rl * span + k]);                                   \
                coop_total = e32_acc_top(a2);                                                                           \
            }                                                                                                           \
            break;                                                                                                      \
        }                                                                                                               \
        if (t == 0 && live) {                                                                                           \
            int cnt = xp == 1 ? 1 : lim - base;                                                                         \
            for (int k = 0; k < cnt; k++)                                                                               \
                e32_acc_push(acc, terms[rl * span + k]);                                                                \
        }                                                                                                               \
        if (nr > 1)                                                                                                     \
            threadgroup_barrier(mem_flags::mem_threadgroup);                                                            \
    }                                                                                                                   \
    if (t == 0 && live) {                                                                                               \
        float total = coop ? coop_total : e32_acc_done(acc);                                                            \
        out[row] = has_res != 0 ? res[row] + total : total;                                                             \
    }                                                                                                                   \
}
#ifdef __METAL_VERSION__
LAYER32_PRODUCT(product_u4i8_f32_c32, 32)
LAYER32_PRODUCT(product_u4i8_f32_c64, 64)
LAYER32_PRODUCT(product_u4i8_f32_c128, 128)
LAYER32_PRODUCT(product_u4i8_f32_c256, 256)
LAYER32_PRODUCT(product_u4i8_f32_c512, 512)
#endif
