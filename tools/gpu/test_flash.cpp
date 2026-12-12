// Runs msl/flash.h's `attn_flash_tok` (std.gpu.55) as C++ and compares each token and head's attention with a double-precision
// reference written from the definition (not from the kernel): causal softmax of `q . k * scale` over the positions up to the
// token's own, times the values. A SIMD group is 32 threads that meet at every `simd_*` call and SIMD-group barrier; a
// SIMD-group matrix is held whole by every lane (each lane makes the same product, in the order k = 0 .. 7 with fused
// multiply-adds, as the SPIR-V translation does), and lane 0 stores it. The caches hold exactly the positions the kernel may
// read (the batch's last rounded up to 8, past the written ones zero as std.gpu.3's buffers), the queries exactly `ntok` rows
// with NaN in the unused heads: run under `-fsanitize=address` an out-of-range read fails. With more than one part the parts
// are added as `attn_merge_tok` adds them. Prints the largest error of the kernel and of a plain f32 sum (the order of
// `attn_two_tok`'s terms differs only in how the lanes add) against the reference; exit status 1 above the bound.
#include <barrier>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <thread>
#include <vector>
#include <algorithm>
typedef unsigned int uint;
typedef unsigned long ulong;
typedef _Float16 half;
using std::max;
using std::min;
#define kernel
#define device
#define constant const
struct ulong2 {
    ulong x, y;
    ulong2(ulong a, ulong b) : x(a), y(b) {}
};
template <class T, class U> static T as_type(U u) { T t; static_assert(sizeof(T) == sizeof(U), "size"); memcpy(&t, &u, sizeof t); return t; }
namespace mem_flags { enum { mem_none, mem_threadgroup }; }
static std::barrier<> *bar;
static float xch[32];
thread_local int my_lane;
static void simdgroup_barrier(int) { bar->arrive_and_wait(); }
static float simd_sum(float x) {
    xch[my_lane] = x;
    bar->arrive_and_wait();
    float s = 0.0f;
    for (int i = 0; i < 32; i++) s += xch[i];
    bar->arrive_and_wait();
    return s;
}
static float simd_max(float x) {
    xch[my_lane] = x;
    bar->arrive_and_wait();
    float s = -INFINITY;
    for (int i = 0; i < 32; i++) s = max(s, xch[i]);
    bar->arrive_and_wait();
    return s;
}
struct simdgroup_float8x8 {
    float v[64];
    simdgroup_float8x8() {}
    explicit simdgroup_float8x8(float d) { for (int i = 0; i < 64; i++) v[i] = i % 9 == 0 ? d : 0.0f; }
};
struct simdgroup_half8x8 {
    half v[64];
};
template <class M, class P> static void simdgroup_load(M &m, const P *src, long per_row, ulong2 o = ulong2(0, 0), bool tr = false) {
    for (int r = 0; r < 8; r++)
        for (int c = 0; c < 8; c++) m.v[r * 8 + c] = tr ? src[(o.y + c) * per_row + o.x + r] : src[(o.y + r) * per_row + o.x + c];
}
template <class M, class P> static void simdgroup_store(const M &m, P *dst, long per_row) {
    if (my_lane != 0) return;
    for (int r = 0; r < 8; r++)
        for (int c = 0; c < 8; c++) dst[r * per_row + c] = m.v[r * 8 + c];
}
template <class A, class B, class C> static void simdgroup_multiply_accumulate(simdgroup_float8x8 &d, const A &a, const B &b, const C &c) {
    simdgroup_float8x8 t;
    for (int r = 0; r < 8; r++)
        for (int j = 0; j < 8; j++) {
            float s = float(c.v[r * 8 + j]);
            for (int k = 0; k < 8; k++) s = std::fma(float(a.v[r * 8 + k]), float(b.v[k * 8 + j]), s);
            t.v[r * 8 + j] = s;
        }
    d = t;
}
template <class A, class B> static void simdgroup_multiply(simdgroup_float8x8 &d, const A &a, const B &b) {
    simdgroup_multiply_accumulate(d, a, b, simdgroup_float8x8(0.0f));
}
#include "flash.cpp.h"

struct Case { int nkv, rep, pos0, ntok, nc; };

static int run(const Case &cs, std::mt19937 &rng, double &worst, double &worst32) {
    const int D = FA_D;
    int nh = cs.nkv * cs.rep, full = cs.pos0 + cs.ntok, cap = (full + 7) / 8 * 8;
    int qstride = nh * D + 2 * cs.nkv * D;
    std::uniform_real_distribution<float> un(-1.0f, 1.0f);
    std::vector<float> qkv(size_t(cs.ntok) * qstride, NAN);
    for (int t = 0; t < cs.ntok; t++)
        for (int e = 0; e < nh * D; e++) qkv[size_t(t) * qstride + e] = 2.0f * un(rng);
    std::vector<half> kc(size_t(cap) * cs.nkv * D, half(0.0f)), vc(kc.size(), half(0.0f));
    for (size_t e = 0; e < size_t(full) * cs.nkv * D; e++) {
        kc[e] = half(un(rng));
        vc[e] = half(un(rng));
    }
    std::vector<float> out(size_t(cs.ntok) * nh * D, NAN);
    std::vector<float> part(size_t(cs.ntok) * nh * cs.nc * (D + 4), NAN);
    float scale = 1.0f / std::sqrt(float(D));
    int sb = as_type<int>(scale);
    int span = ((full + cs.nc - 1) / cs.nc + FA_BK - 1) / FA_BK * FA_BK;
    int units = cs.rep * ((cs.ntok + 7) / 8);
    int ntg = (units + FA_NSG - 1) / FA_NSG;
    int ngroups = cs.nkv * ntg * cs.nc;
    for (int g = 0; g < ngroups; g++)
        for (int sg = 0; sg < FA_NSG; sg++) {
            std::barrier<> b(32);
            bar = &b;
            std::vector<std::thread> th;
            for (int lane = 0; lane < 32; lane++)
                th.emplace_back([&, lane] {
                    my_lane = lane;
                    attn_flash_tok(qkv.data(), kc.data(), vc.data(), out.data(), part.data(), cs.pos0, cs.ntok, cs.nkv, cs.rep, sb,
                                   qstride, cs.nc, span, uint(g), uint(sg), uint(lane));
                });
            for (auto &t : th) t.join();
        }
    if (cs.nc > 1)
        // as `attn_merge_body`
        for (int gh = 0; gh < cs.ntok * nh; gh++) {
            const float *pp = part.data() + size_t(gh) * cs.nc * (D + 4);
            float mx = -INFINITY;
            for (int c = 0; c < cs.nc; c++) mx = max(mx, pp[c * (D + 4)]);
            float tot = 0.0f;
            std::vector<float> o(D, 0.0f);
            for (int c = 0; c < cs.nc; c++) {
                const float *pc = pp + c * (D + 4);
                float f = pc[0] == -INFINITY ? 0.0f : std::exp(pc[0] - mx);
                tot = std::fma(pc[1], f, tot);
                for (int d = 0; d < D; d++) o[d] = std::fma(pc[4 + d], f, o[d]);
            }
            for (int d = 0; d < D; d++) out[size_t(gh) * D + d] = o[d] / tot;
        }
    int bad = 0;
    for (int t = 0; t < cs.ntok; t++)
        for (int h = 0; h < nh; h++) {
            int kvh = h / cs.rep, n = cs.pos0 + t + 1;
            const float *q = qkv.data() + size_t(t) * qstride + h * D;
            std::vector<double> s(n);
            std::vector<float> s32(n);
            double mx = -INFINITY;
            float mx32 = -INFINITY;
            for (int p = 0; p < n; p++) {
                double d = 0.0;
                float d32 = 0.0f;
                for (int e = 0; e < D; e++) {
                    d += double(q[e]) * double(kc[(size_t(p) * cs.nkv + kvh) * D + e]);
                    d32 = std::fma(q[e], float(kc[(size_t(p) * cs.nkv + kvh) * D + e]), d32);
                }
                s[p] = d * double(scale);
                s32[p] = d32 * scale;
                mx = max(mx, s[p]);
                mx32 = max(mx32, s32[p]);
            }
            double tot = 0.0;
            float tot32 = 0.0f;
            for (int p = 0; p < n; p++) {
                s[p] = std::exp(s[p] - mx);
                tot += s[p];
                s32[p] = std::exp(s32[p] - mx32);
                tot32 += s32[p];
            }
            for (int e = 0; e < D; e++) {
                double o = 0.0;
                float o32 = 0.0f;
                for (int p = 0; p < n; p++) {
                    o += s[p] * double(vc[(size_t(p) * cs.nkv + kvh) * D + e]);
                    o32 = std::fma(s32[p], float(vc[(size_t(p) * cs.nkv + kvh) * D + e]), o32);
                }
                o /= tot;
                o32 /= tot32;
                double got = out[(size_t(t) * nh + h) * D + e];
                double err = std::fabs(got - o);
                if (!(err <= 2e-5)) {
                    if (bad < 5) printf("  t %d h %d e %d: %.8f, want %.8f\n", t, h, e, got, o);
                    bad++;
                }
                worst = max(worst, err);
                worst32 = max(worst32, std::fabs(double(o32) - o));
            }
        }
    return bad;
}

int main() {
    std::mt19937 rng(2026);
    Case cases[] = {
        {1, 1, 0, 1, 1},   {2, 6, 0, 64, 1},  {2, 6, 0, 13, 1},  {2, 6, 37, 21, 1}, {2, 6, 300, 64, 1}, {1, 4, 5, 3, 1},
        {2, 6, 300, 64, 3}, {2, 6, 520, 9, 5}, {4, 2, 70, 30, 2}, {2, 1, 129, 40, 4}, {1, 8, 0, 64, 2},  {3, 3, 1000, 17, 7},
    };
    int bad = 0;
    double worst = 0.0, worst32 = 0.0;
    for (const Case &cs : cases) {
        int b = run(cs, rng, worst, worst32);
        if (b) printf("flash D %d BK %d: nkv %d rep %d pos0 %d ntok %d nc %d: %d wrong\n", FA_D, FA_BK, cs.nkv, cs.rep, cs.pos0, cs.ntok, cs.nc, b);
        bad += b;
    }
    printf("flash D %d BK %d NSG %d: %s, largest error %.3g (a plain f32 sum: %.3g)\n", FA_D, FA_BK, FA_NSG, bad ? "FAIL" : "ok", worst, worst32);
    return bad ? 1 : 0;
}
