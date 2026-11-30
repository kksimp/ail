// Device ops of the f32 decode profile (std.gpu.25, ADR 1369): the same ops as ops.h with
// single-precision numbers, which the GPU does natively, so a token costs a few percent of the exact binary64 profile's.
// The profile is defined by its order of operations, and the CPU reference computes the same `f32` bits: every `+ - * /`
// and `sqrt` is correctly rounded (the compile options of std.gpu.4 turn fast math off; the pragma below forbids fused
// multiply-add), `exp` is `exp32` (Cephes' expf with explicit operations), a dot is the 16-lane order of std.tensor.5
// with every product and sum rounded to `f32`. A number held in a buffer is 4 bytes. Same three trailing positions as ops.h.
#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#pragma METAL fp contract(off)
#define OPS_ARGS uint i [[thread_position_in_grid]], uint lid [[thread_position_in_threadgroup]], uint gid [[threadgroup_position_in_grid]]
#define SF_THREAD thread
static inline float f32_sqrt(float x) { return precise::sqrt(x); }
#else
#ifndef OPS_ARGS
#define OPS_ARGS uint i, uint lid, uint gid
#endif
#define SF_THREAD
static inline float f32_sqrt(float x) { return precise::sqrt(x); }
#endif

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

// Halves 16 partial sums, then the std.tensor.5 final two steps: ((s0 + s2) + (s1 + s3)).
static inline float e32_halve16(SF_THREAD float *s) {
    for (int l = 0; l < 8; l++) s[l] = s[l] + s[l + 8];
    for (int l = 0; l < 4; l++) s[l] = s[l] + s[l + 4];
    return (s[0] + s[2]) + (s[1] + s[3]);
}

// RMSNorm (std.gpu.25): y[i] = x[i] * k * w[i], k = 1 / sqrt(ss / n + eps); mode 0 sums x[i] * x[i] in order, mode 1 in the
// dot order of 16 lanes. One threadgroup of 64.
kernel void rms_f32(
    device const float *x [[buffer(0)]],
    device const float *w [[buffer(1)]],
    device float *y [[buffer(2)]],
    constant int &n [[buffer(3)]],
    constant int &eps_bits [[buffer(4)]],
    constant int &mode [[buffer(5)]],
    OPS_ARGS)
{
    threadgroup float part[16];
    threadgroup float kk[1];
    threadgroup float sq[4096];
    int body = (n / 16) * 16;
    bool tg_sq = n <= 4096;
    for (int j = int(lid); j < n; j += 64) {
        float v = x[j] * x[j];
        if (tg_sq) sq[j] = v; else y[j] = v;
    }
    threadgroup_barrier(mem_flags::mem_device | mem_flags::mem_threadgroup);
    if (mode == 1 && lid < 16) {
        float acc = 0.0f;
        for (int j = int(lid); j < body; j += 16) acc = acc + (tg_sq ? sq[j] : y[j]);
        part[lid] = acc;
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (lid == 0) {
        float ss;
        if (mode == 1) {
            float loc[16];
            for (int l = 0; l < 16; l++) loc[l] = part[l];
            ss = e32_halve16(loc);
            for (int j = body; j < n; j++) ss = ss + (tg_sq ? sq[j] : y[j]);
        } else {
            ss = 0.0f;
            for (int j = 0; j < n; j++) ss = ss + (tg_sq ? sq[j] : y[j]);
        }
        float m = ss / float(n) + as_type<float>(eps_bits);
        kk[0] = 1.0f / f32_sqrt(m);
    }
    threadgroup_barrier(mem_flags::mem_device | mem_flags::mem_threadgroup);
    float k = kk[0];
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
    threadgroup float sumbuf[1];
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
    if (lid == 0) {
        float sum = 0.0f;
        for (int t = 0; t < n; t++) sum = sum + s[t];
        sumbuf[0] = sum;
    }
    threadgroup_barrier(mem_flags::mem_device);
    float sum = sumbuf[0];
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

static inline float e32_scale(ushort h, int sfmt) {
    return sfmt == 1 ? as_type<float>(uint(h) << 16) : float(as_type<half>(h));
}

// The finished float of a row from the sums of an integer kernel (see fold_f64): the same five modes with `f32` terms, the
// groups added in order from 0.0f; `float(v)` rounds the integer to nearest even. A threadgroup of 32 finishes 32
// consecutive outputs (row * lanes + lane; faster than fold_f32 below 32768 outputs, slower above): the 32 threads compute the terms of one output's 32 groups together (the loads
// run along g), then each thread adds its own output's terms in order. `outs` = rows * lanes.
kernel void fold_f32t(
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
    constant int &outs [[buffer(19)]],
    OPS_ARGS)
{
    threadgroup float tile[32][33];
    int base = int(gid) * 32;
    float acc = 0.0f;
    for (int g0 = 0; g0 < groups; g0 += 32) {
        int g = g0 + int(lid);
        for (int o = 0; o < 32; o++) {
            int idx = base + o;
            float term = 0.0f;
            if (g < groups && idx < outs) {
                int lane = idx % lanes;
                int row = idx / lanes;
                int at = (row * groups + g) * tw + lane;
                float sxg = sx[lane * groups + g];
                float s = e32_scale(sc[soff + row * srow + g * sgrp], sfmt);
                if (mode == 4) {
                    float dmin = e32_scale(bi[boff + row * brow + g * bgrp], sfmt);
                    float fa = float(sums[at]);
                    float fb = float(sums[pstride + at]);
                    term = sxg * (s * fa - dmin * fb);
                } else {
                    long v = long(sums[at]);
                    if (mode == 0 || mode == 2) v += 256 * long(sums[pstride + at]) + 65536 * long(sums[2 * pstride + at]);
                    float fv = float(v);
                    if (mode == 0) {
                        float b = e32_scale(bi[boff + row * brow + g * bgrp], sfmt);
                        term = s * sxg * fv + b * xs[lane * groups + g];
                    } else if (mode == 1) {
                        float b = e32_scale(bi[boff + row * brow + g * bgrp], sfmt);
                        term = s * (sxg * fv + cx[lane * groups + g]) + b * xs[lane * groups + g];
                    } else if (mode == 2) {
                        term = s * sxg * fv;
                    } else {
                        term = s * (sxg * fv + cx[lane * groups + g]);
                    }
                }
            }
            tile[o][lid] = term;
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
        int cnt = groups - g0 < 32 ? groups - g0 : 32;
        for (int k = 0; k < cnt; k++) acc = acc + tile[lid][k];
        threadgroup_barrier(mem_flags::mem_threadgroup);
    }
    if (base + int(lid) < outs) out[base + int(lid)] = acc;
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
    constant int &outs [[buffer(19)]],
    OPS_ARGS)
{
    threadgroup float terms[32];
    int idx = int(gid);
    int lane = idx % lanes;
    int row = idx / lanes;
    float acc = 0.0f;
    for (int g0 = 0; g0 < groups; g0 += 32) {
        int g = g0 + int(lid);
        float term = 0.0f;
        if (g < groups) {
            int at = (row * groups + g) * tw + lane;
            float sxg = sx[lane * groups + g];
            float s = e32_scale(sc[soff + row * srow + g * sgrp], sfmt);
            if (mode == 4) {
                float dmin = e32_scale(bi[boff + row * brow + g * bgrp], sfmt);
                float fa = float(sums[at]);
                float fb = float(sums[pstride + at]);
                term = sxg * (s * fa - dmin * fb);
            } else {
                long v = long(sums[at]);
                if (mode == 0 || mode == 2) v += 256 * long(sums[pstride + at]) + 65536 * long(sums[2 * pstride + at]);
                float fv = float(v);
                if (mode == 0) {
                    float b = e32_scale(bi[boff + row * brow + g * bgrp], sfmt);
                    term = s * sxg * fv + b * xs[lane * groups + g];
                } else if (mode == 1) {
                    float b = e32_scale(bi[boff + row * brow + g * bgrp], sfmt);
                    term = s * (sxg * fv + cx[lane * groups + g]) + b * xs[lane * groups + g];
                } else if (mode == 2) {
                    term = s * sxg * fv;
                } else {
                    term = s * (sxg * fv + cx[lane * groups + g]);
                }
            }
        }
        terms[lid] = term;
        threadgroup_barrier(mem_flags::mem_threadgroup);
        if (lid == 0) {
            int cnt = groups - g0 < 32 ? groups - g0 : 32;
            for (int k = 0; k < cnt; k++) acc = acc + terms[k];
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
    }
    if (lid == 0) out[idx] = acc;
}
