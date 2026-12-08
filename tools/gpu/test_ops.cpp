// Runs every kernel of msl/ops.h as C++ (a serial/threaded stand-in for a Metal dispatch) and compares it with the
// CPU's expression computed on hardware doubles (std.gpu.10-13). Exit status 1 on any difference.
#include <cstdio>
#include <cstring>
#include <cmath>
#include <random>
#include <vector>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <functional>
#include <algorithm>
typedef unsigned int uint;
typedef unsigned short ushort;
typedef unsigned long ulong;
#define kernel
#define device
#define constant const
typedef unsigned char uchar;
#define threadgroup static
#define threadgroup_barrier(x) shim_barrier()
namespace mem_flags { enum { mem_threadgroup, mem_device }; }
static std::mutex bm; static std::condition_variable bc; static int b_count = 0, b_total = 1, b_gen = 0;
static void shim_barrier() {
    std::unique_lock<std::mutex> l(bm);
    int g = b_gen;
    if (++b_count == b_total) { b_count = 0; b_gen++; bc.notify_all(); }
    else bc.wait(l, [&] { return g != b_gen; });
}
#pragma GCC diagnostic ignored "-Wattributes"
#include "msl/sf64.h"
#include "msl/ops.h"
typedef std::function<void(uint, uint, uint)> K;
static void dispatch(uint total, uint tg, K k) {
    for (uint g = 0; g * tg < total; g++) {
        b_total = tg; b_count = 0;
        if (tg == 1) { k(g, 0, g); continue; }
        std::vector<std::thread> ts;
        for (uint t = 0; t < tg; t++) ts.emplace_back([&, t, g] { k(g * tg + t, t, g); });
        for (auto &t : ts) t.join();
    }
}
static sf_u64 bits(double d) { sf_u64 u; memcpy(&u, &d, 8); return u; }
static double dbl(sf_u64 u) { double d; memcpy(&d, &u, 8); return d; }
static std::mt19937_64 rng(99);
static double rnd(double scale) { return ((double)(rng() % 2000001) / 1000000.0 - 1.0) * scale; }
static long fails = 0, checks = 0;
static void same(const char *what, int idx, sf_u64 got, sf_u64 want) {
    checks++;
    if (got != want && !(sf_isnan(got) && sf_isnan(want))) {
        if (fails++ < 20) printf("FAIL %s[%d]: got %016llx (%.17g) want %016llx (%.17g)\n", what, idx, (unsigned long long)got, dbl(got), (unsigned long long)want, dbl(want));
    }
}
static double cpu_exp(double x) { return dbl(sf_exp(bits(x))); }  // sf_exp is checked against AIL's exp separately
static std::vector<sf_u64> vec(int n, double scale) { std::vector<sf_u64> v(n); for (auto &x : v) x = bits(rnd(scale)); return v; }
static unsigned short f16bits(double a) { _Float16 h = (_Float16)a; unsigned short b; memcpy(&b, &h, 2); return b; }
static double f16val(unsigned short b) { _Float16 h; memcpy(&h, &b, 2); return (double)h; }

static void test_rms(int n, int mode) {
    auto x = vec(n, 3.0), w = vec(n, 2.0); std::vector<sf_u64> y(n);
    double eps = 0.000001;
    int lo = (int)(uint)(bits(eps) & 0xFFFFFFFF), hi = (int)(uint)(bits(eps) >> 32);
    dispatch(64, 64, [&](uint i, uint l, uint g) { rms_f64(x.data(), w.data(), y.data(), n, lo, hi, mode, i, l, g); });
    double ss = 0;
    if (mode == 0) { for (int j = 0; j < n; j++) ss += dbl(x[j]) * dbl(x[j]); }
    else {
        int body = n / 16 * 16; double p[16] = {0};
        for (int j = 0; j < body; j++) p[j % 16] += dbl(x[j]) * dbl(x[j]);
        for (int l = 0; l < 8; l++) p[l] += p[l + 8];
        for (int l = 0; l < 4; l++) p[l] += p[l + 4];
        ss = (p[0] + p[2]) + (p[1] + p[3]);
        for (int j = body; j < n; j++) ss += dbl(x[j]) * dbl(x[j]);
    }
    double k = 1.0 / std::sqrt(ss / (double)n + eps);
    for (int j = 0; j < n; j++) same("rms", j, y[j], bits(dbl(x[j]) * k * dbl(w[j])));
}
static void test_rope(int nh, int hd) {
    int half = hd / 2;
    auto v = vec(nh * hd, 4.0), cs = vec(half, 1.0), sn = vec(half, 1.0);
    auto want = v;
    for (int h = 0; h < nh; h++) for (int i = 0; i < half; i++) {
        int b = h * hd; double a = dbl(v[b + i]), c = dbl(v[b + i + half]);
        want[b + i] = bits(a * dbl(cs[i]) - c * dbl(sn[i]));
        want[b + i + half] = bits(c * dbl(cs[i]) + a * dbl(sn[i]));
    }
    dispatch(nh * half, 1, [&](uint i, uint l, uint g) { rope_f64(v.data(), cs.data(), sn.data(), hd, i, l, g); });
    for (int j = 0; j < nh * hd; j++) same("rope", j, v[j], want[j]);
}
static void test_elem(int n) {
    auto a = vec(n, 30.0), b = vec(n, 5.0); std::vector<sf_u64> o(n), o2(n);
    a[0] = bits(-800.0); a[1] = bits(800.0); a[2] = bits(0.0); a[3] = bits(-0.0);
    dispatch(n, 1, [&](uint i, uint l, uint g) { add_f64(a.data(), b.data(), o.data(), i, l, g); });
    dispatch(n, 1, [&](uint i, uint l, uint g) { swiglu_f64(a.data(), b.data(), o2.data(), i, l, g); });
    for (int j = 0; j < n; j++) {
        same("add", j, o[j], bits(dbl(a[j]) + dbl(b[j])));
        double g = dbl(a[j]);
        same("swiglu", j, o2[j], bits(g / (1.0 + cpu_exp(-g)) * dbl(b[j])));
    }
}
static void test_kv(int w, int pos) {
    auto k = vec(w, 300.0), v = vec(w, 0.01);
    k[0] = bits(70000.0); v[1] = bits(1e-9); v[2] = bits(-65519.0);
    std::vector<ushort> kc((pos + 1) * w), vc((pos + 1) * w);
    dispatch(w, 1, [&](uint i, uint l, uint g) { kv_append_f16(k.data(), v.data(), kc.data(), vc.data(), pos, w, i, l, g); });
    for (int j = 0; j < w; j++) { same("kc", j, kc[pos * w + j], f16bits(dbl(k[j]))); same("vc", j, vc[pos * w + j], f16bits(dbl(v[j]))); }
}
static void test_attn(int heads, int nkv, int hd, int n, bool fast = false) {
    int rep = heads / nkv, maxn = n + 5;
    auto q = vec(heads * hd, 1.5); std::vector<sf_u64> sc(heads * (maxn + hd * ((maxn + 15) / 16))), out(heads * hd);
    std::vector<ushort> kc(n * nkv * hd), vc(n * nkv * hd);
    for (auto &x : kc) x = f16bits(rnd(2.0));
    for (auto &x : vc) x = f16bits(rnd(1.0));
    double scale = 1.0 / std::sqrt((double)hd);
    int lo = (int)(uint)(bits(scale) & 0xFFFFFFFF), hi = (int)(uint)(bits(scale) >> 32);
    if (fast) {
        int blocks = (n + 3) / 4, nb = (n + 15) / 16;
        dispatch(heads * blocks * 64, 64, [&](uint i, uint l, uint g) { attn_scores_f16(q.data(), kc.data(), sc.data(), n, nkv, rep, hd, maxn, lo, hi, i, l, g); });
        dispatch(heads * 64, 64, [&](uint i, uint l, uint g) { attn_softmax_f16(sc.data(), n, hd, maxn, i, l, g); });
        dispatch(heads * hd * nb, 1, [&](uint i, uint l, uint g) { attn_blocks_f16(vc.data(), sc.data(), n, nkv, rep, hd, maxn, i, l, g); });
        dispatch(heads * hd, 1, [&](uint i, uint l, uint g) { attn_sum_f16(sc.data(), out.data(), n, hd, maxn, i, l, g); });
    } else
    dispatch(heads * 64, 64, [&](uint i, uint l, uint g) { attn_f16(q.data(), kc.data(), vc.data(), sc.data(), out.data(), n, nkv, rep, hd, maxn, lo, hi, i, l, g); });
    for (int h = 0; h < heads; h++) {
        int kvh = h / rep;
        std::vector<double> s(n);
        for (int t = 0; t < n; t++) {
            int body = hd / 16 * 16; double p[16] = {0}; double acc;
            for (int j = 0; j < body; j++) p[j % 16] += dbl(q[h * hd + j]) * f16val(kc[(t * nkv + kvh) * hd + j]);
            if (body > 0) { for (int l = 0; l < 8; l++) p[l] += p[l + 8]; for (int l = 0; l < 4; l++) p[l] += p[l + 4]; acc = (p[0] + p[2]) + (p[1] + p[3]); } else acc = 0.0;
            for (int j = body; j < hd; j++) acc += dbl(q[h * hd + j]) * f16val(kc[(t * nkv + kvh) * hd + j]);
            s[t] = acc * scale;
        }
        double mx = -1.0e300; for (double v : s) if (v > mx) mx = v;
        double sum = 0; for (int t = 0; t < n; t++) { s[t] = cpu_exp(s[t] - mx); sum += s[t]; }
        std::vector<double> wt(((n + 15) / 16) * 16, 0.0);
        for (int t = 0; t < n; t++) wt[t] = s[t] / sum;
        for (int f = 0; f < hd; f++) {
            double o = 0;
            for (int j = 0; j < (n + 15) / 16; j++) {
                double p[16];
                for (int l = 0; l < 16; l++) { int t = j * 16 + l; p[l] = 0.0 + wt[t] * (t < n ? f16val(vc[(t * nkv + kvh) * hd + f]) : 0.0); }
                for (int l = 0; l < 8; l++) p[l] += p[l + 8]; for (int l = 0; l < 4; l++) p[l] += p[l + 4];
                o += (p[0] + p[2]) + (p[1] + p[3]);
            }
            same("attn", h * hd + f, out[h * hd + f], bits(o));
        }
    }
}
static void test_argmax(int n, bool ties) {
    auto x = vec(n, 10.0);
    if (ties) { x[n / 3] = bits(50.0); x[n - 1] = bits(50.0); x[n / 2] = bits(50.0); }
    int o = -1;
    dispatch(256, 256, [&](uint i, uint l, uint g) { argmax_f64(x.data(), &o, n, i, l, g); });
    int best = 0; for (int i = 1; i < n; i++) if (dbl(x[i]) > dbl(x[best])) best = i;
    same("argmax", 0, (sf_u64)o, (sf_u64)best);
}
static void test_fold(int mode, int rows, int groups, int tw) {
    int planes = (mode == 0 || mode == 2) ? 3 : (mode == 4 ? 2 : 1);
    int pstride = rows * groups * tw;
    std::vector<int> sums(planes * pstride);
    for (int i = 0; i < planes * pstride; i++) sums[i] = (int)(rng() % 400001) - 200000 + (i < pstride ? (int)(rng() % 3000000) : 0);
    std::vector<ushort> sc(rows * groups + 64), bi(rows * groups + 64);
    for (auto &x : sc) x = f16bits(rnd(0.1)); for (auto &x : bi) x = f16bits(rnd(0.5));
    auto sx = vec(tw * groups, 0.01), cx = vec(tw * groups, 3.0), xs = vec(tw * groups, 20.0); std::vector<sf_u64> out(rows * tw);
    dispatch(rows * tw, 1, [&](uint i, uint l, uint g) { fold_f64(sums.data(), sc.data(), bi.data(), sx.data(), cx.data(), xs.data(), out.data(), groups, tw, mode, pstride, 3, groups, 1, 5, groups, 1, tw, 0, i, l, g); });
    for (int r = 0; r < rows; r++) for (int lane = 0; lane < tw; lane++) {
        double acc = 0.0;
        for (int g = 0; g < groups; g++) {
            int at = (r * groups + g) * tw + lane;
            double s = f16val(sc[3 + r * groups + g]), b = f16val(bi[5 + r * groups + g]), sxg = dbl(sx[lane * groups + g]), cxg = dbl(cx[lane * groups + g]), xsg = dbl(xs[lane * groups + g]);
            if (mode == 4) { acc += sxg * (s * (double)sums[at] - b * (double)sums[pstride + at]); continue; }
            long long v = sums[at]; if (planes == 3) v += 256LL * sums[pstride + at] + 65536LL * sums[2 * pstride + at];
            double fv = (double)v;
            if (mode == 0) acc += s * sxg * fv + b * xsg;
            else if (mode == 1) acc += s * (sxg * fv + cxg) + b * xsg;
            else if (mode == 2) acc += s * sxg * fv;
            else acc += s * (sxg * fv + cxg);
        }
        same("fold", r * tw + lane, out[r * tw + lane], bits(acc));
    }
}
// Modes 5 to 9 (kksimp/ail#2473), against ail-llm's CPU expressions written out (`rows4k` and `rows16`).
static int ref_scale16(const unsigned char *b, int j, bool q3) {
    if (!q3) return (int)(signed char)b[192 + j];
    int lo = j < 8 ? (b[96 + j] & 15) : (b[96 + j - 8] >> 4);
    int hi = (b[104 + j % 4] >> (2 * (j / 4))) & 3;
    return (lo | (hi << 4)) - 32;
}
static void test_fold_k(int mode, int rows, int nb, int tw, int lanes) {
    bool k16 = mode >= 6, q3 = mode >= 8, three = mode == 5 || mode == 6 || mode == 8;
    int bs = q3 ? 110 : 210;
    int groups = k16 ? 16 * nb : nb;
    int pstride = rows * groups * tw;
    std::vector<int> sums((k16 ? 1 : 2) * pstride);
    for (auto &x : sums) x = (int)(rng() % 400001) - 200000;
    std::vector<unsigned char> wbytes(16 + rows * nb * bs + 2);
    for (auto &x : wbytes) x = (unsigned char)(rng() & 255);
    for (int r = 0; r < rows; r++) for (int b = 0; b < nb; b++) {
        unsigned short d = f16bits(rnd(0.05)); unsigned char *blk = &wbytes[16 + (r * nb + b) * bs];
        blk[q3 ? 108 : 208] = d & 255; blk[q3 ? 109 : 209] = d >> 8;
    }
    std::vector<unsigned short> sc(rows * groups + 64), bi(rows * groups + 64);
    for (auto &x : sc) x = f16bits(rnd(0.1)); for (auto &x : bi) x = f16bits(rnd(0.5));
    auto sx = vec(lanes * groups, 0.01), cx = vec(lanes * groups, 3.0), xs = vec(lanes * groups, 20.0);
    std::vector<sf_u64> out(rows * lanes);
    const unsigned short *scp = k16 ? (const unsigned short *)wbytes.data() : sc.data();
    int soff = k16 ? 16 : 3, srow = k16 ? nb * bs : groups, sgrp = k16 ? bs : 1;
    dispatch(rows * lanes, 1, [&](uint i, uint l, uint g) { fold_f64(sums.data(), (const ushort *)scp, bi.data(), sx.data(), cx.data(), xs.data(), out.data(), groups, tw, mode, pstride, soff, srow, sgrp, 5, groups, 1, lanes, 0, i, l, g); });
    auto v3 = [&](int at) { return (double)((long long)sums[at] + 256LL * sums[at + 1] + 65536LL * sums[at + 2]); };
    for (int r = 0; r < rows; r++) for (int lane = 0; lane < lanes; lane++) {
        double acc = 0.0;
        if (mode == 5) {
            for (int g = 0; g < groups; g++) {
                int at = (r * groups + g) * tw + lane;
                double d = f16val(sc[3 + r * groups + g]), dmin = f16val(bi[5 + r * groups + g]);
                acc += dbl(sx[lane * groups + g]) * (d * v3(at) - dmin * v3(pstride + at));
            }
        } else {
            for (int g = 0; g + 1 < groups; g += 2) {
                const unsigned char *blk = &wbytes[16 + (r * nb + g / 16) * bs];
                unsigned short dh = blk[q3 ? 108 : 208] | (blk[q3 ? 109 : 209] << 8);
                double dd = f16val(dh);
                double sa = dd * (double)ref_scale16(blk, g % 16, q3), sb = dd * (double)ref_scale16(blk, g % 16 + 1, q3);
                int at = (r * groups + g) * tw + lane;
                double sx0 = dbl(sx[lane * groups + g]), sx1 = dbl(sx[lane * groups + g + 1]);
                if (three) acc += sa * sx0 * v3(at) + sb * sx1 * v3(at + tw);
                else {
                    acc += sa * (sx0 * (double)sums[at] + dbl(cx[lane * groups + g]));
                    acc += sb * (sx1 * (double)sums[at + tw] + dbl(cx[lane * groups + g + 1]));
                }
            }
        }
        same("fold_k", r * lanes + lane, out[r * lanes + lane], bits(acc));
    }
}
int main() {
    for (int mode : {0, 1}) for (int n : {1, 15, 16, 17, 37, 128, 1536}) test_rms(n, mode);
    test_rope(3, 8); test_rope(4, 128);
    test_elem(2000);
    test_kv(40, 0); test_kv(40, 7);
    for (int n : {1, 2, 15, 16, 17, 33, 70}) { for (bool f : {false, true}) { test_attn(4, 2, 16, n, f); test_attn(2, 1, 40, n, f); test_attn(4, 2, 12, n, f); } }
    test_attn(6, 2, 128, 200); test_attn(6, 2, 128, 200, true);
    for (int n : {1, 5, 255, 256, 257, 1000, 30000}) { test_argmax(n, false); test_argmax(n, true); }
    for (int mode = 0; mode < 5; mode++) { test_fold(mode, 9, 12, 1); test_fold(mode, 5, 48, 4); test_fold(mode, 3, 7, 8); }
    for (int mode : {5, 6, 8}) { test_fold_k(mode, 7, 3, 4, 1); test_fold_k(mode, 3, 1, 8, 1); }
    for (int mode : {7, 9}) { test_fold_k(mode, 7, 3, 4, 4); test_fold_k(mode, 5, 2, 1, 1); test_fold_k(mode, 2, 4, 8, 3); }
    printf("%ld checks, %ld failures\n", checks, fails);
    return fails != 0;
}
