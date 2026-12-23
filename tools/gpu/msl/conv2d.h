// std.gpu.69 (std.gpu.conv): the 2-D product of convolutions and transposed convolutions, channels last; std/gpu/conv.ail
// holds it as CONV2D_MSL (tools/gpu/gen_conv_msl.py). Tested as C++ by tools/gpu/test_conv2d.sh.
//
// It is dense.h's product with each token's numbers gathered from the picture: token (a, b) of nky x nkx has jy x jx taps of
// `cin` numbers, tap (m, n) read from position (a * sty - pady + m * dly, b * stx - padx + n * dlx), zeros outside. A plain
// convolution has a token an output position and a row a filter. A transposed one by (sh, sw) has a token an input step and
// sh * sw * oc rows: the output positions (ry, rx) between two steps, each with every filter; its taps are the
// ceil(kh / sh) x ceil(kw / sw) steps whose windows overlap there. The filters are read where they are, never rearranged.
#include "tile.h"

// a / b for 0 <= a < 2^20 with `inv` = 1 / b: the loads divide at every step, and an integer division costs many times as much.
// Exact: (a + 0.5) / b is at least 0.5 / b from a whole number, more than 2^20 / b times the error of a few ulps.
static inline int c2_div(int a, float inv) { return int((float(a) + 0.5f) * inv); }

// Four activations of a token from its number `k` on, of `total`: its first tap is at (hy, wx).
static inline float4 c2_x(device const float *x, int k, int total, int cin, int jx, float icin, float ijx, int hy, int wx, int dly,
                          int dlx, int h, int w, int xs) {
    float4 r = float4(0.0f);
    if (cin % 4 == 0) {
        int tap = c2_div(k, icin);
        int m = c2_div(tap, ijx);
        int hi = hy + m * dly;
        int wi = wx + (tap - m * jx) * dlx;
        if (k < total && hi >= 0 && hi < h && wi >= 0 && wi < w)
            r = *(device const packed_float4 *)(x + (long(hi) * long(w) + long(wi)) * long(xs) + long(k - tap * cin));
    } else {
        float z[4];
        for (int c = 0; c < 4; c++) {
            int tap = c2_div(k + c, icin);
            int m = c2_div(tap, ijx);
            int hi = hy + m * dly;
            int wi = wx + (tap - m * jx) * dlx;
            z[c] = 0.0f;
            if (k + c < total && hi >= 0 && hi < h && wi >= 0 && wi < w)
                z[c] = x[(long(hi) * long(w) + long(wi)) * long(xs) + long(k + c - tap * cin)];
        }
        r = float4(z[0], z[1], z[2], z[3]);
    }
    return r;
}

// Four weights of a transposed convolution's row from its number `k` on: filter `f`, output position (ry, rx) past a step, so
// tap (m, n) is the filter's tap (ry + (jy - 1 - m) * sh, rx + (jx - 1 - n) * sw), zero where the kernel has no such tap.
static inline float4 c2_wt(device const DN_W *f, int k, int total, int cin, int jy, int jx, float icin, float ijx, int ry,
                           int rx, int sh, int sw, int kh, int kw) {
    float4 r = float4(0.0f);
    if (cin % 4 == 0) {
        int tap = c2_div(k, icin);
        int m = c2_div(tap, ijx);
        int ky = ry + (jy - 1 - m) * sh;
        int kx = rx + (jx - 1 - (tap - m * jx)) * sw;
        if (k < total && ky < kh && kx < kw) r = dn_w(f + long(ky * kw + kx) * long(cin) + long(k - tap * cin), 4);
    } else {
        float z[4];
        for (int c = 0; c < 4; c++) {
            int tap = c2_div(k + c, icin);
            int m = c2_div(tap, ijx);
            int ky = ry + (jy - 1 - m) * sh;
            int kx = rx + (jx - 1 - (tap - m * jx)) * sw;
            z[c] = 0.0f;
            if (k + c < total && ky < kh && kx < kw) {
                float4 one = dn_w(f + long(ky * kw + kx) * long(cin) + long(k + c - tap * cin), 1);
                z[c] = one.x;
            }
        }
        r = float4(z[0], z[1], z[2], z[3]);
    }
    return r;
}

// The sum of row `r` for token `t` to its place: bias, then the leaky ReLU, then the GELU, then the residual.
static inline void c2_put(device float *out, device const float *bias, device const float *res, int t, int r, float s, int nkx, int oc,
                          int sy, int sx, int oy, int ox, int oh, int ow, int ostride, int obase, int flags, float slope, float scale) {
    int a = t / nkx;
    // only a transposed convolution has more rows than filters
    int phase = (flags & 8) != 0 ? r / oc : 0;
    int o = r - phase * oc;
    int ry = (flags & 8) != 0 ? phase / sx : 0;
    int y = a * sy + oy + ry;
    int x = (t - a * nkx) * sx + ox + (phase - ry * sx);
    if (y >= 0 && y < oh && x >= 0 && x < ow) {
        long at = (long(y) * long(ow) + long(x)) * long(ostride) + long(obase + o);
        float v = s;
        if ((flags & 1) != 0) v = v + bias[o];
        if (v < 0.0f) v = v * slope;
        if ((flags & 4) != 0) v = dn_gelu(v);
        if ((flags & 2) != 0) v = res[at] + scale * v;
        out[at] = v;
    }
}
#define DN_PUT(t, r, s) \
    c2_put(out, bias, res, t, r, s, nkx, oc, ny, nx, oy, ox, oh, ow, ostride, obase, flags, as_type<float>(slopeb), as_type<float>(scaleb))

// Flags: 1 bias, 2 residual, 4 GELU, 8 transposed (then no dilation). `xs` numbers a position of `x`, from number `xat`.
kernel void conv2d(
    device const DN_W *w [[buffer(0)]],
    device const float *x [[buffer(1)]],
    device const float *bias [[buffer(2)]],
    device const float *res [[buffer(3)]],
    device float *out [[buffer(4)]],
    constant int &ih [[buffer(5)]],
    constant int &iw [[buffer(6)]],
    constant int &cin [[buffer(7)]],
    constant int &xs_ [[buffer(8)]],
    constant int &xat [[buffer(9)]],
    constant int &oc [[buffer(10)]],
    constant int &kh [[buffer(11)]],
    constant int &kw [[buffer(12)]],
    constant int &sh [[buffer(13)]],
    constant int &sw [[buffer(14)]],
    constant int &ph [[buffer(15)]],
    constant int &pw [[buffer(16)]],
    constant int &dh [[buffer(17)]],
    constant int &dw [[buffer(18)]],
    constant int &oh [[buffer(19)]],
    constant int &ow [[buffer(20)]],
    constant int &ostride [[buffer(21)]],
    constant int &obase [[buffer(22)]],
    constant int &wat [[buffer(23)]],
    constant int &flags [[buffer(24)]],
    constant int &slopeb [[buffer(25)]],
    constant int &scaleb [[buffer(26)]],
    uint tg [[threadgroup_position_in_grid]],
    uint tid [[thread_index_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
#if DN_COOP
#include "tilec_begin.h"
#else
#include "tile_begin.h"
#endif
    bool tr = (flags & 8) != 0;
    // output positions a token makes, taps a token has, and the first step whose windows reach the output
    int ny = tr ? sh : 1;
    int nx = tr ? sw : 1;
    int jy = tr ? (kh + sh - 1) / sh : kh;
    int jx = tr ? (kw + sw - 1) / sw : kw;
    int qy = tr ? ph / sh : 0;
    int qx = tr ? pw / sw : 0;
    int nky = tr ? (ph + oh - 1) / sh - qy + 1 : oh;
    int nkx = tr ? (pw + ow - 1) / sw - qx + 1 : ow;
    int sty = tr ? 1 : sh;
    int stx = tr ? 1 : sw;
    int pady = tr ? jy - 1 - qy : ph;
    int padx = tr ? jx - 1 - qx : pw;
    int oy = tr ? qy * sh - ph : 0;
    int ox = tr ? qx * sw - pw : 0;
    int ntok = nky * nkx;
    int rows = ny * nx * oc;
    int cols = jy * jx * cin;
    int kn = kh * kw * cin;
    int nrt = (rows + DN_BN - 1) / DN_BN;
    int r0 = (int(tg) % nrt) * DN_BN;
    int t0 = (int(tg) / nrt) * DN_BM;
    device const float *xp = x + long(xat);
    float icin = 1.0f / float(cin);
    float ijx = 1.0f / float(jx);
    // where this thread's tokens start in the picture and its rows in the weights: the same at every step
    int hy[DN_NX];
    int wx[DN_NX];
    bool xl[DN_NX];
    for (int q = 0; q < DN_NX; q++) {
        int e = int(tid) + DN_NT * q;
        int t = t0 + e / DN_KV;
        int a = t / nkx;
        hy[q] = a * sty - pady;
        wx[q] = (t - a * nkx) * stx - padx;
        xl[q] = e < DN_BM * DN_KV && t < ntok;
    }
    long wo[DN_NW];
    int ry[DN_NW];
    int rx[DN_NW];
    bool wl[DN_NW];
    for (int q = 0; q < DN_NW; q++) {
        int e = int(tid) * DN_NW + q;
        int r = r0 + e / DN_KV;
        int phase = tr ? r / oc : 0;
        ry[q] = tr ? phase / nx : 0;
        rx[q] = phase - ry[q] * nx;
        wo[q] = long(wat) + long(r - phase * oc) * long(kn);
        wl[q] = DN_WIN(e) && r < rows;
    }
    for (int k0 = 0; k0 < cols; k0 += DN_KV * 4) {
        float4 u[DN_NX];
        float4 v[DN_NW];
        for (int q = 0; q < DN_NX; q++) {
            u[q] = float4(0.0f);
            if (xl[q]) u[q] = c2_x(xp, k0 + int(tid) % DN_KV * 4, cols, cin, jx, icin, ijx, hy[q], wx[q], dh, dw, ih, iw, xs_);
        }
        for (int q = 0; q < DN_NW; q++) {
            int k = k0 + (int(tid) * DN_NW + q) % DN_KV * 4;
            v[q] = float4(0.0f);
            if (wl[q]) {
                if (tr) {
                    v[q] = c2_wt(w + wo[q], k, cols, cin, jy, jx, icin, ijx, ry[q], rx[q], sh, sw, kh, kw);
                } else if (k < cols) {
                    v[q] = dn_w(w + wo[q] + long(k), cols - k);
                }
            }
        }
#if DN_COOP
#include "tilec_step.h"
#else
#include "tile_step.h"
#endif
    }
#if DN_COOP
#include "tilec_end.h"
#else
#include "tile_end.h"
#endif
}
