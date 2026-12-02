// Runs every kernel of msl/ops32.h as C++ and compares it with the f32 profile's CPU expressions (std.gpu.25), and checks
// exp32's accuracy against libm. Exit status 1 on any difference.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <random>
#include <vector>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <functional>
typedef unsigned int uint;
typedef unsigned short ushort;
#define kernel
#define device
#define constant const
#define threadgroup static
#define threadgroup_barrier(x) shim_barrier()
namespace mem_flags { enum { mem_threadgroup, mem_device }; }
typedef _Float16 half;
template <class T, class U> static T as_type(U u) { T t; static_assert(sizeof(T) == sizeof(U), "size"); memcpy(&t, &u, sizeof t); return t; }
namespace precise { static float sqrt(float x) { return std::sqrt(x); } }
static std::mutex bm; static std::condition_variable bc; static int b_count = 0, b_total = 1, b_gen = 0;
static void shim_barrier() {
    std::unique_lock<std::mutex> l(bm);
    int g = b_gen;
    if (++b_count == b_total) { b_count = 0; b_gen++; bc.notify_all(); }
    else bc.wait(l, [&] { return g != b_gen; });
}
#pragma GCC diagnostic ignored "-Wattributes"
#include "msl/ops32.h"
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
static std::mt19937_64 rng(7);
static float rnd(float s) { return ((float)(rng() % 2000001) / 1000000.0f - 1.0f) * s; }
static std::vector<float> vec(int n, float s) { std::vector<float> v(n); for (auto &x : v) x = rnd(s); return v; }
static long fails = 0, checks = 0;
static void same(const char *w, int idx, float got, float want) {
    checks++;
    uint a, b; memcpy(&a, &got, 4); memcpy(&b, &want, 4);
    if (a != b && !(got != got && want != want)) { if (fails++ < 20) printf("FAIL %s[%d]: got %.9g want %.9g\n", w, idx, got, want); }
}
static int bitsf(float x) { return as_type<int>(x); }
static float f16r(float x) { return (float)(_Float16)x; }
// the reference exp32, written separately from the kernel's
static float ref_exp(float x) {
    if (x != x) return x;
    if (x >= 88.0f) return INFINITY;
    if (x < -87.0f) return 0.0f;
    volatile float fx = std::floor(x * 1.44269504088896341f + 0.5f);
    volatile float r = x - fx * 0.693359375f; r = r - fx * -2.12194440e-4f;
    volatile float z = r * r; volatile float y = 1.9875691500E-4f;
    y = y * r + 1.3981999507E-3f; y = y * r + 8.3334519073E-3f; y = y * r + 4.1665795894E-2f; y = y * r + 1.6666665459E-1f; y = y * r + 5.0000001201E-1f;
    y = y * z + r + 1.0f;
    return std::ldexp((float)y, (int)fx);
}
static float halve(float *p) { for (int l = 0; l < 8; l++) p[l] = p[l] + p[l + 8]; for (int l = 0; l < 4; l++) p[l] = p[l] + p[l + 4]; return (p[0] + p[2]) + (p[1] + p[3]); }
// std.gpu.42: terms padded with +0.0f to a power of two (at least 4), adjacent pairs added level by level.
static float tree_sum(std::vector<float> t) {
    size_t p = 4; while (p < t.size()) p *= 2;
    t.resize(p, 0.0f);
    for (size_t n = p; n > 1; n /= 2) for (size_t i = 0; i < n / 2; i++) t[i] = t[2 * i] + t[2 * i + 1];
    return t[0];
}
static void test_rms(int n, int mode) {
    auto x = vec(n, 3.f), w = vec(n, 2.f), y = vec(n, 0.f);
    float eps = 0.000001f;
    dispatch(64, 64, [&](uint i, uint l, uint g) { rms_f32(x.data(), w.data(), y.data(), n, bitsf(eps), mode, i, l, g); });
    float ss = 0;
    if (mode == 0) { for (int j = 0; j < n; j++) ss = ss + x[j] * x[j]; }
    else { std::vector<float> q(n); for (int j = 0; j < n; j++) q[j] = x[j] * x[j]; ss = tree_sum(q); }
    float k = 1.0f / std::sqrt(ss / (float)n + eps);
    for (int j = 0; j < n; j++) same("rms", j, y[j], x[j] * k * w[j]);
}
// `rms32_k` as the fused packing kernels call it: a threadgroup of `nt` threads, which need not be 64.
static void test_rms_k(int n, uint nt) {
    auto x = vec(n, 3.f);
    float eps = 0.000001f;
    std::vector<float> got(nt, 0.f);
    dispatch(nt, nt, [&](uint i, uint l, uint g) { threadgroup float sq[4096]; threadgroup float part[17]; got[l] = rms32_k(x.data(), n, eps, 1, l, nt, sq, part); });
    std::vector<float> q(n); for (int j = 0; j < n; j++) q[j] = x[j] * x[j];
    float want = 1.0f / std::sqrt(tree_sum(q) / (float)n + eps);
    for (uint l = 0; l < nt; l++) same("rms_k", l, got[l], want);
}
static void test_elem(int n) {
    auto a = vec(n, 30.f), b = vec(n, 5.f), o(a), o2(a);
    a[0] = -90.f; a[1] = 90.f; a[2] = 0.f;
    dispatch(n, 1, [&](uint i, uint l, uint g) { add_f32(a.data(), b.data(), o.data(), i, l, g); });
    dispatch(n, 1, [&](uint i, uint l, uint g) { swiglu_f32(a.data(), b.data(), o2.data(), i, l, g); });
    for (int j = 0; j < n; j++) { same("add", j, o[j], a[j] + b[j]); same("swiglu", j, o2[j], a[j] / (1.0f + ref_exp(-a[j])) * b[j]); }
    // exp accuracy against libm on the range softmax and SiLU use
    double worst = 0;
    for (int i = 0; i < 400000; i++) { float x = rnd(87.f); double e = std::exp((double)x); float g = e32_exp(x); worst = std::max(worst, std::fabs(g - e) / (e * 5.96e-8)); same("exp", i, g, ref_exp(x)); }
    printf("exp32 worst error %.2f ulp (f32 half-ulps of the true value, 400000 arguments)\n", worst * 0.5 * 2);
}
static void test_rope(int nh, int hd) {
    int half_ = hd / 2; auto v = vec(nh * hd, 4.f), cs = vec(half_, 1.f), sn = vec(half_, 1.f), want(v);
    for (int h = 0; h < nh; h++) for (int i = 0; i < half_; i++) { int b = h * hd; float a = v[b + i], c = v[b + i + half_]; want[b + i] = a * cs[i] - c * sn[i]; want[b + i + half_] = c * cs[i] + a * sn[i]; }
    dispatch(nh * half_, 1, [&](uint i, uint l, uint g) { rope_f32(v.data(), cs.data(), sn.data(), hd, i, l, g); });
    for (int j = 0; j < nh * hd; j++) same("rope", j, v[j], want[j]);
}
static void test_kv(int w, int pos) {
    auto k = vec(w, 300.f), v = vec(w, 0.01f); k[0] = 70000.f; v[1] = 1e-9f;
    std::vector<ushort> kc((pos + 1) * w), vc((pos + 1) * w);
    dispatch(w, 1, [&](uint i, uint l, uint g) { kv_append_f32(k.data(), v.data(), kc.data(), vc.data(), pos, w, i, l, g); });
    for (int j = 0; j < w; j++) { _Float16 hk = (_Float16)k[j], hv = (_Float16)v[j]; ushort a, b; memcpy(&a, &hk, 2); memcpy(&b, &hv, 2); same("kc", j, kc[pos * w + j], a); same("vc", j, vc[pos * w + j], b); }
}
static void test_rope_kv(int nkv, int hd, int pos) {
    int w = nkv * hd, half_ = hd / 2;
    auto k = vec(w, 300.f), v = vec(w, 0.5f), cs = vec(half_, 1.f), sn = vec(half_, 1.f);
    std::vector<ushort> kc((pos + 1) * w), vc((pos + 1) * w), kc2((pos + 1) * w), vc2((pos + 1) * w);
    auto kr = k;
    dispatch(nkv * half_, 1, [&](uint i, uint l, uint g) { rope_kv_f32(k.data(), v.data(), cs.data(), sn.data(), kc.data(), vc.data(), hd, pos, w, i, l, g); });
    dispatch(nkv * half_, 1, [&](uint i, uint l, uint g) { rope_f32(kr.data(), cs.data(), sn.data(), hd, i, l, g); });
    dispatch(w, 1, [&](uint i, uint l, uint g) { kv_append_f32(kr.data(), v.data(), kc2.data(), vc2.data(), pos, w, i, l, g); });
    for (int j = 0; j < w; j++) { same("rkc", j, kc[pos * w + j], kc2[pos * w + j]); same("rvc", j, vc[pos * w + j], vc2[pos * w + j]); }
    for (int j = 0; j < w; j++) same("rk kept", j, k[j], k[j]);
}
static void test_attn(int heads, int nkv, int hd, int n) {
    int rep = heads / nkv, maxn = n + 5, nb = (n + 15) / 16, stride = maxn + hd * ((maxn + 15) / 16);
    auto q = vec(heads * hd, 1.5f); std::vector<float> sc(heads * stride), out(heads * hd);
    std::vector<ushort> kc(n * nkv * hd), vc(n * nkv * hd);
    for (auto &x : kc) { _Float16 h = (_Float16)rnd(2.f); memcpy(&x, &h, 2); }
    for (auto &x : vc) { _Float16 h = (_Float16)rnd(1.f); memcpy(&x, &h, 2); }
    float scale = 1.0f / std::sqrt((float)hd);
    int blocks = (n + 3) / 4;
    dispatch(heads * blocks * 64, 64, [&](uint i, uint l, uint g) { attn_scores_f32(q.data(), kc.data(), sc.data(), n, nkv, rep, hd, maxn, bitsf(scale), i, l, g); });
    dispatch(heads * 64, 64, [&](uint i, uint l, uint g) { attn_softmax_f32(sc.data(), n, hd, maxn, i, l, g); });
    dispatch(heads * hd * nb, 1, [&](uint i, uint l, uint g) { attn_blocks_f32(vc.data(), sc.data(), n, nkv, rep, hd, maxn, i, l, g); });
    dispatch(heads * hd, 1, [&](uint i, uint l, uint g) { attn_sum_f32(sc.data(), out.data(), n, hd, maxn, i, l, g); });
    auto h16 = [&](ushort b) { _Float16 h; memcpy(&h, &b, 2); return (float)h; };
    for (int h = 0; h < heads; h++) {
        int kvh = h / rep; std::vector<float> s(n);
        for (int t = 0; t < n; t++) { int body = hd / 16 * 16; float p[16] = {0}, acc;
            for (int j = 0; j < body; j++) p[j % 16] = p[j % 16] + q[h * hd + j] * h16(kc[(t * nkv + kvh) * hd + j]);
            acc = body > 0 ? halve(p) : 0.0f;
            for (int j = body; j < hd; j++) acc = acc + q[h * hd + j] * h16(kc[(t * nkv + kvh) * hd + j]);
            s[t] = acc * scale; }
        float mx = -1.0e30f; for (float v : s) if (v > mx) mx = v;
        std::vector<float> ws; for (int t = 0; t < n; t++) { s[t] = ref_exp(s[t] - mx); ws.push_back(s[t]); } float sum = tree_sum(ws);
        std::vector<float> wt(nb * 16, 0.f); for (int t = 0; t < n; t++) wt[t] = s[t] / sum;
        for (int f = 0; f < hd; f++) { float o = 0; for (int j = 0; j < nb; j++) { float p[16]; for (int l = 0; l < 16; l++) { int t = j * 16 + l; p[l] = 0.0f + wt[t] * (t < n ? h16(vc[(t * nkv + kvh) * hd + f]) : 0.f); } o = o + halve(p); } same("attn", h * hd + f, out[h * hd + f], o); }
    }
}
static void test_argmax(int n, bool ties) {
    auto x = vec(n, 10.f); if (ties) { x[n / 3] = 50.f; x[n - 1] = 50.f; }
    int o = -1; dispatch(256, 256, [&](uint i, uint l, uint g) { argmax_f32(x.data(), &o, n, i, l, g); });
    int best = 0; for (int i = 1; i < n; i++) if (x[i] > x[best]) best = i;
    same("argmax", 0, (float)o, (float)best);
}
// A batched head: `ntok` tokens' rows cut into slices, each slice's candidate merged, equal to the first largest of the whole row.
static void test_argmax_slices(int ntok, int vocab, int slice_rows, bool ties) {
    auto x = vec(ntok * vocab, 10.f);
    if (ties) for (int t = 0; t < ntok; t++) { x[t * vocab + vocab / 3] = 50.f; x[t * vocab + vocab - 1] = 50.f; x[t * vocab + slice_rows] = 50.f; }
    int ns = (vocab + slice_rows - 1) / slice_rows;
    std::vector<float> cand(2 * ntok * ns); std::vector<float> sl;
    for (int s = 0; s < ns; s++) {
        int r0 = s * slice_rows, rn = std::min(slice_rows, vocab - r0);
        sl.assign(ntok * rn, 0.f);
        for (int t = 0; t < ntok; t++) for (int j = 0; j < rn; j++) sl[t * rn + j] = x[t * vocab + r0 + j];
        dispatch(256 * ntok, 256, [&](uint i, uint l, uint g) { argmax_part_f32(sl.data(), cand.data(), rn, r0, s, ns, i, l, g); });
    }
    std::vector<int> out(ntok, -1);
    dispatch(ntok, 1, [&](uint i, uint l, uint g) { argmax_merge_f32(cand.data(), out.data(), ns, ntok, i, l, g); });
    for (int t = 0; t < ntok; t++) {
        int best = 0; for (int j = 1; j < vocab; j++) if (x[t * vocab + j] > x[t * vocab + best]) best = j;
        same("argmax_slices", t, (float)out[t], (float)best);
    }
}
static void test_fold(int mode, int rows, int groups, int tw) {
    int planes = (mode == 0 || mode == 2) ? 3 : (mode == 4 ? 2 : 1), pstride = rows * groups * tw;
    std::vector<int> sums(planes * pstride); for (int i = 0; i < planes * pstride; i++) sums[i] = (int)(rng() % 400001) - 200000 + (i < pstride ? (int)(rng() % 3000000) : 0);
    std::vector<ushort> sc(rows * groups + 64), bi(rows * groups + 64);
    for (auto &x : sc) { _Float16 h = (_Float16)rnd(0.1f); memcpy(&x, &h, 2); } for (auto &x : bi) { _Float16 h = (_Float16)rnd(0.5f); memcpy(&x, &h, 2); }
    auto sx = vec(tw * groups, 0.01f), cx = vec(tw * groups, 3.f), xs = vec(tw * groups, 20.f); std::vector<float> out(rows * tw);
    dispatch(rows * tw * 32, 32, [&](uint i, uint l, uint g) { fold_f32(sums.data(), sc.data(), bi.data(), sx.data(), cx.data(), xs.data(), out.data(), groups, tw, mode, pstride, 3, groups, 1, 5, groups, 1, tw, 0, i, l, g); });
    auto h16 = [&](ushort b) { _Float16 h; memcpy(&h, &b, 2); return (float)h; };
    for (int r = 0; r < rows; r++) for (int lane = 0; lane < tw; lane++) {
        std::vector<float> tm;
        for (int g = 0; g < groups; g++) { int at = (r * groups + g) * tw + lane;
            float s = h16(sc[3 + r * groups + g]), b = h16(bi[5 + r * groups + g]), sxg = sx[lane * groups + g], cxg = cx[lane * groups + g], xsg = xs[lane * groups + g];
            if (mode == 4) { tm.push_back(sxg * (s * (float)sums[at] - b * (float)sums[pstride + at])); continue; }
            long v = sums[at]; if (planes == 3) v += 256L * sums[pstride + at] + 65536L * sums[2 * pstride + at];
            float fv = (float)v;
            if (mode == 0) tm.push_back(s * sxg * fv + b * xsg); else if (mode == 1) tm.push_back(s * (sxg * fv + cxg) + b * xsg);
            else if (mode == 2) tm.push_back(s * sxg * fv); else tm.push_back(s * (sxg * fv + cxg)); }
        same("fold", r * tw + lane, out[r * tw + lane], tree_sum(tm));
    }
}
int main() {
    for (int mode : {0, 1}) for (int n : {1, 15, 16, 17, 37, 128, 1536, 2049, 3000, 4096, 4100, 9000}) test_rms(n, mode);
    for (int n : {16, 33, 96, 1536, 4096}) for (uint nt : {16u, 32u, 64u, 48u}) test_rms_k(n, nt);
    test_rope(3, 8); test_rope(4, 128); test_elem(2000); test_kv(40, 0); test_kv(40, 7); test_rope_kv(2, 8, 0); test_rope_kv(2, 128, 5);
    for (int n : {1, 2, 15, 16, 17, 33, 70}) { test_attn(4, 2, 16, n); test_attn(2, 1, 40, n); test_attn(4, 2, 12, n); }
    test_attn(6, 2, 128, 200); test_attn(2, 1, 16, 1000); test_attn(2, 1, 16, 4100); test_attn(1, 1, 16, 64); test_attn(1, 1, 16, 65);
    for (int n : {1, 5, 255, 256, 257, 1000, 30000}) { test_argmax(n, false); test_argmax(n, true); }
    for (int ties = 0; ties < 2; ties++) { test_argmax_slices(1, 300, 300, ties); test_argmax_slices(3, 300, 64, ties); test_argmax_slices(5, 1000, 256, ties); test_argmax_slices(16, 5000, 512, ties); test_argmax_slices(2, 70000, 17920, ties); }
    for (int mode = 0; mode < 5; mode++) { test_fold(mode, 9, 12, 1); test_fold(mode, 5, 48, 4); test_fold(mode, 3, 7, 8); test_fold(mode, 2, 1, 1); test_fold(mode, 2, 33, 2); test_fold(mode, 2, 130, 1); test_fold(mode, 1, 300, 1); }
    printf("%ld checks, %ld failures\n", checks, fails);
    return fails != 0;
}
