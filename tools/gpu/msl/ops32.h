// Device ops of the f32 decode profile (std.gpu.25, ADR 1369): the same ops as ops.h with
// single-precision numbers, which the GPU does natively, so a token costs a few percent of the exact binary64 profile's.
// The profile is defined by its order of operations, and the CPU reference computes the same `f32` bits: every `+ - * /`
// and `sqrt` is correctly rounded (the compile options of std.gpu.4 turn fast math off; the pragma below forbids fused
// multiply-add), `exp` is `exp32` (Cephes' expf with explicit operations), a dot is the 16-lane order of std.tensor.5
// with every product and sum rounded to `f32`. A number held in a buffer is 4 bytes. Same three trailing positions as ops.h.
#include "fold32.h"

// 2^k for -126 <= k <= 127.
static inline float e32_pow2(int k) { return as_type<float>(uint(k + 127) << 23); }

// exp32(x): 0 below -87, +infinity from 88 up (NaN gives NaN), otherwise Cephes' expf: x = k ln2 + r with k = floor(x * log2e
// + 0.5), r = (x - k * C1) - k * C2, e^r = (((((P0 r + P1) r + P2) r + P3) r + P4) r + P5) r^2 + r + 1, times 2^k.
static inline float e32_exp(float x) {
    if (x != x) return x;
    if (x >= 88.0f) return as_type<float>(0x7F800000u);
    if (x < -87.0f) return 0.0f;
    float fx = floor(x * 1.44269504088896341f + 0.5f);
    float r = x - fx * 0.693359375f;
    r = r - fx * -2.12194440e-4f;
    float z = r * r;
    float y = 1.9875691500E-4f;
    y = y * r + 1.3981999507E-3f;
    y = y * r + 8.3334519073E-3f;
    y = y * r + 4.1665795894E-2f;
    y = y * r + 1.6666665459E-1f;
    y = y * r + 5.0000001201E-1f;
    y = y * z + r + 1.0f;
    return y * e32_pow2(int(fx));
}

// RMSNorm (std.gpu.25): y[i] = x[i] * k * w[i], k = 1 / sqrt(ss / n + eps); mode 0 sums x[i] * x[i] in order, mode 1 as the tree
// of std.gpu.42. One threadgroup of 64.
kernel void rms_f32(
    device const float *x [[buffer(0)]],
    device const float *w [[buffer(1)]],
    device float *y [[buffer(2)]],
    constant int &n [[buffer(3)]],
    constant int &eps_bits [[buffer(4)]],
    constant int &mode [[buffer(5)]],
    OPS_ARGS)
{
    threadgroup float sq[4096];
    threadgroup float part[17];
    float eps = as_type<float>(eps_bits);
    if (n <= 4096) {
        float k = rms32_k(x, n, eps, mode, lid, 64, sq, part);
        for (int j = int(lid); j < n; j += 64) y[j] = x[j] * k * w[j];
        return;
    }
    // Longer than the threadgroup's memory: the squares go through y.
    for (int j = int(lid); j < n; j += 64) y[j] = x[j] * x[j];
    threadgroup_barrier(mem_flags::mem_device);
    float ss;
    if (mode == 1) {
        ss = e32_tree_dev(y, n, lid, 64, sq);
    } else {
        if (lid == 0) {
            float acc = 0.0f;
            for (int j = 0; j < n; j++) acc = acc + y[j];
            part[16] = acc;
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
        ss = part[16];
    }
    float k = 1.0f / f32_sqrt(ss / float(n) + eps);
    threadgroup_barrier(mem_flags::mem_device | mem_flags::mem_threadgroup);
    for (int j = int(lid); j < n; j += 64) y[j] = x[j] * k * w[j];
}

kernel void rope_f32(
    device float *v [[buffer(0)]],
    device const float *cs [[buffer(1)]],
    device const float *sn [[buffer(2)]],
    constant int &hd [[buffer(3)]],
    OPS_ARGS)
{
    int half_ = hd / 2;
    int h = int(i) / half_;
    int k = int(i) % half_;
    int b = h * hd;
    float a = v[b + k];
    float c = v[b + k + half_];
    v[b + k] = a * cs[k] - c * sn[k];
    v[b + k + half_] = c * cs[k] + a * sn[k];
}

kernel void add_f32(
    device const float *a [[buffer(0)]],
    device const float *b [[buffer(1)]],
    device float *out [[buffer(2)]],
    OPS_ARGS)
{
    out[i] = a[i] + b[i];
}

// out[i] = g[i] / (1.0 + exp32(-g[i])) * u[i].
kernel void swiglu_f32(
    device const float *g [[buffer(0)]],
    device const float *u [[buffer(1)]],
    device float *out [[buffer(2)]],
    OPS_ARGS)
{
    float gi = g[i];
    out[i] = gi / (1.0f + e32_exp(-gi)) * u[i];
}

kernel void kv_append_f32(
    device const float *k [[buffer(0)]],
    device const float *v [[buffer(1)]],
    device ushort *kc [[buffer(2)]],
    device ushort *vc [[buffer(3)]],
    constant int &pos [[buffer(4)]],
    constant int &w [[buffer(5)]],
    OPS_ARGS)
{
    kc[pos * w + int(i)] = as_type<ushort>(half(k[i]));
    vc[pos * w + int(i)] = as_type<ushort>(half(v[i]));
}

// rope_f32 on the keys and kv_append_f32 in one dispatch (std.gpu.25): thread i rotates the pair (b + k, b + k + hd / 2) of
// key head h = i / (hd / 2), writes both results as halves at position pos of kc, and writes the matching two values of v to
// vc. The keys in `k` are left as they were. Same bits as the two dispatches in a row. `w` = nkv * hd, n = w / 2 threads.
kernel void rope_kv_f32(
    device const float *k [[buffer(0)]],
    device const float *v [[buffer(1)]],
    device const float *cs [[buffer(2)]],
    device const float *sn [[buffer(3)]],
    device ushort *kc [[buffer(4)]],
    device ushort *vc [[buffer(5)]],
    constant int &hd [[buffer(6)]],
    constant int &pos [[buffer(7)]],
    constant int &w [[buffer(8)]],
    OPS_ARGS)
{
    int half_ = hd / 2;
    int h = int(i) / half_;
    int j = int(i) % half_;
    int b = h * hd;
    float a = k[b + j];
    float c = k[b + j + half_];
    kc[pos * w + b + j] = as_type<ushort>(half(a * cs[j] - c * sn[j]));
    kc[pos * w + b + j + half_] = as_type<ushort>(half(c * cs[j] + a * sn[j]));
    vc[pos * w + b + j] = as_type<ushort>(half(v[b + j]));
    vc[pos * w + b + j + half_] = as_type<ushort>(half(v[b + j + half_]));
}

static inline float e32_f16(ushort h) { return float(as_type<half>(h)); }

// Attention in four passes (see ops.h): scratch is heads * (maxn + hd * nb) floats, nb = (maxn + 15) / 16.
kernel void attn_scores_f32(
    device const float *q [[buffer(0)]],
    device const ushort *kc [[buffer(1)]],
    device float *sc [[buffer(2)]],
    constant int &n [[buffer(3)]],
    constant int &nkv [[buffer(4)]],
    constant int &rep [[buffer(5)]],
    constant int &hd [[buffer(6)]],
    constant int &maxn [[buffer(7)]],
    constant int &scale_bits [[buffer(8)]],
    OPS_ARGS)
{
    threadgroup float tp[64];
    int blocks = (n + 3) / 4;
    int h = int(gid) / blocks;
    int t = (int(gid) % blocks) * 4 + int(lid) / 16;
    int l = int(lid) % 16;
    int kvh = h / rep;
    int body = (hd / 16) * 16;
    float acc = 0.0f;
    if (t < n) {
        device const ushort *kp = kc + (t * nkv + kvh) * hd;
        device const float *qh = q + h * hd;
        for (int j = l; j < body; j += 16) acc = acc + qh[j] * e32_f16(kp[j]);
    }
    tp[lid] = acc;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (l == 0 && t < n) {
        float p[16];
        for (int k = 0; k < 16; k++) p[k] = tp[lid + k];
        float r = body > 0 ? e32_halve16(p) : 0.0f;
        device const ushort *kp = kc + (t * nkv + kvh) * hd;
        device const float *qh = q + h * hd;
        for (int j = body; j < hd; j++) r = r + qh[j] * e32_f16(kp[j]);
        sc[h * (maxn + hd * ((maxn + 15) / 16)) + t] = r * as_type<float>(scale_bits);
    }
}

kernel void attn_softmax_f32(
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

kernel void attn_blocks_f32(
    device const ushort *vc [[buffer(0)]],
    device float *sc [[buffer(1)]],
    constant int &n [[buffer(2)]],
    constant int &nkv [[buffer(3)]],
    constant int &rep [[buffer(4)]],
    constant int &hd [[buffer(5)]],
    constant int &maxn [[buffer(6)]],
    OPS_ARGS)
{
    int nb = (n + 15) / 16;
    int j = int(i) % nb;
    int f = (int(i) / nb) % hd;
    int h = int(i) / (nb * hd);
    int kvh = h / rep;
    device float *s = sc + h * (maxn + hd * ((maxn + 15) / 16));
    float part[16];
    for (int l = 0; l < 16; l++) {
        int t = j * 16 + l;
        float wv = t < n ? s[t] : 0.0f;
        part[l] = 0.0f + wv * (t < n ? e32_f16(vc[(t * nkv + kvh) * hd + f]) : 0.0f);
    }
    s[maxn + f * ((maxn + 15) / 16) + j] = e32_halve16(part);
}

kernel void attn_sum_f32(
    device const float *sc [[buffer(0)]],
    device float *out [[buffer(1)]],
    constant int &n [[buffer(2)]],
    constant int &hd [[buffer(3)]],
    constant int &maxn [[buffer(4)]],
    OPS_ARGS)
{
    int f = int(i) % hd;
    int h = int(i) / hd;
    device const float *s = sc + h * (maxn + hd * ((maxn + 15) / 16)) + maxn + f * ((maxn + 15) / 16);
    float o = 0.0f;
    int nb = (n + 15) / 16;
    for (int j = 0; j < nb; j++) o = o + s[j];
    out[i] = o;
}

// The first largest of x[0..n) (one threadgroup of 256).
kernel void argmax_f32(
    device const float *x [[buffer(0)]],
    device int *out [[buffer(1)]],
    constant int &n [[buffer(2)]],
    OPS_ARGS)
{
    threadgroup float bv[256];
    threadgroup int bi[256];
    int best = int(lid) < n ? int(lid) : 0;
    for (int j = int(lid) + 256; j < n; j += 256) if (x[j] > x[best]) best = j;
    bv[lid] = x[best];
    bi[lid] = best;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (lid == 0) {
        int b = bi[0];
        float v = bv[0];
        for (int l = 1; l < 256; l++) {
            if (bv[l] > v || (!(v > bv[l]) && bi[l] < b)) { v = bv[l]; b = bi[l]; }
        }
        out[0] = b;
    }
}

// The first largest of each token's slice of rows (a batched head with a fused argmax): token `gid` of `x` holds `rows`
// numbers (token-major, `x[gid * rows + j]`), the slice starts at row `soff` of the whole vocabulary and is number `slice` of
// `nslices`. Writes its value and its index (`soff` added) to `cand[2 * (gid * nslices + slice)]` and the next float (as bits).
// One threadgroup of 256 a token; the choice is `argmax_f32`'s, the lowest index of the largest.
kernel void argmax_part_f32(
    device const float *x [[buffer(0)]],
    device float *cand [[buffer(1)]],
    constant int &rows [[buffer(2)]],
    constant int &soff [[buffer(3)]],
    constant int &slice [[buffer(4)]],
    constant int &nslices [[buffer(5)]],
    OPS_ARGS)
{
    threadgroup float bv[256];
    threadgroup int bi[256];
    device const float *xt = x + long(gid) * long(rows);
    int best = int(lid) < rows ? int(lid) : 0;
    for (int j = int(lid) + 256; j < rows; j += 256) if (xt[j] > xt[best]) best = j;
    bv[lid] = xt[best];
    bi[lid] = best;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (lid == 0) {
        int b = bi[0];
        float v = bv[0];
        for (int l = 1; l < 256; l++) {
            if (bv[l] > v || (!(v > bv[l]) && bi[l] < b)) { v = bv[l]; b = bi[l]; }
        }
        int at = 2 * (int(gid) * nslices + slice);
        cand[at] = v;
        cand[at + 1] = as_type<float>(b + soff);
    }
}

// The first largest over the slices of `argmax_part_f32`: token `i`'s choice is the first slice's unless a later slice's value
// is larger, so the result is `argmax_f32`'s over the whole row. One thread a token.
kernel void argmax_merge_f32(
    device const float *cand [[buffer(0)]],
    device int *out [[buffer(1)]],
    constant int &nslices [[buffer(2)]],
    constant int &ntok [[buffer(3)]],
    OPS_ARGS)
{
    if (int(i) >= ntok) return;
    int at = 2 * int(i) * nslices;
    float v = cand[at];
    int b = as_type<int>(cand[at + 1]);
    for (int s = 1; s < nslices; s++) {
        float w = cand[at + 2 * s];
        if (w > v) { v = w; b = as_type<int>(cand[at + 2 * s + 1]); }
    }
    out[i] = b;
}

// The finished float of a row from the sums of an integer kernel (see fold_f64): the same five modes with `f32` terms, the
// groups added in order from 0.0f; `float(v)` rounds the integer to nearest even. One threadgroup of 32 an output: the 32 threads compute 32 groups' terms, thread 0 adds them in order.
kernel void fold_f32(
    device const int *sums [[buffer(0)]],
    device const ushort *sc [[buffer(1)]],
    device const ushort *bi [[buffer(2)]],
    device const float *sx [[buffer(3)]],
    device const float *cx [[buffer(4)]],
    device const float *xs [[buffer(5)]],
    device float *out [[buffer(6)]],
    constant int &groups [[buffer(7)]],
    constant int &tw [[buffer(8)]],
    constant int &mode [[buffer(9)]],
    constant int &pstride [[buffer(10)]],
    constant int &soff [[buffer(11)]],
    constant int &srow [[buffer(12)]],
    constant int &sgrp [[buffer(13)]],
    constant int &boff [[buffer(14)]],
    constant int &brow [[buffer(15)]],
    constant int &bgrp [[buffer(16)]],
    constant int &lanes [[buffer(17)]],
    constant int &sfmt [[buffer(18)]],
    OPS_ARGS)
{
    threadgroup float terms[E32_TREE_CAP];
    int idx = int(gid);
    int lane = idx % lanes;
    int row = idx / lanes;
    for (int g = int(lid); g < groups; g += 32) {
        int at = (row * groups + g) * tw + lane;
        float sxg = sx[lane * groups + g];
        float s = e32_scale(sc[soff + row * srow + g * sgrp], sfmt);
        float b = mode == 2 || mode == 3 ? 0.0f : e32_scale(bi[boff + row * brow + g * bgrp], sfmt);
        int a1 = mode == 1 || mode == 3 ? 0 : sums[pstride + at];
        int a2 = mode == 0 || mode == 2 ? sums[2 * pstride + at] : 0;
        float cxg = mode == 1 || mode == 3 ? cx[lane * groups + g] : 0.0f;
        float xsg = mode <= 1 ? xs[lane * groups + g] : 0.0f;
        float term = fold32_term(mode, sums[at], a1, a2, s, b, sxg, cxg, xsg);
        terms[g] = term;
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float acc = e32_tree(terms, groups, lid, 32);
    if (lid == 0) out[idx] = acc;
}
