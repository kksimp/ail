// Runs msl/attndec.h's `attn_dec` and `attn_dec_merge` (the decode step's flash-decoding attention, `token.STEP_DEC`) as C++ and
// compares each query head's attention with a double-precision reference written from the definition (not from the kernel):
// softmax of `q . k * scale` over the positions below `n`, times the values. A threadgroup is `AD_NSG * 32` threads that meet at
// every `threadgroup_barrier`; a SIMD group is 32 of them, and `simd_shuffle_xor` exchanges their numbers at a SIMD-group barrier
// (so every lane of a SIMD group must take the same number of reductions). The caches hold exactly `n` positions and the parts
// and output start as NaN: under `-fsanitize=address` a read past the caches fails, and every output must be written. Prints the
// largest error; exit status 1 above the bound.
// ucontext on macOS needs _XOPEN_SOURCE before any include
#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 600
#endif
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <ucontext.h>
#include <vector>
typedef unsigned int uint;
typedef unsigned long ulong;
typedef unsigned short ushort;
typedef _Float16 half;
using std::max;
using std::min;
using std::exp;
#define kernel
#define device
#define constant const
#define threadgroup
template <class T, class U> static T as_type(U u) { T t; static_assert(sizeof(T) == sizeof(U), "size"); memcpy(&t, &u, sizeof t); return t; }
template <class T> struct V4 {
    T x, y, z, w;
    V4() {}
    explicit V4(T a) : x(a), y(a), z(a), w(a) {}
    V4(T a, T b, T c, T d) : x(a), y(b), z(c), w(d) {}
    template <class U> explicit V4(V4<U> o) : x(T(o.x)), y(T(o.y)), z(T(o.z)), w(T(o.w)) {}
    V4 operator*(V4 o) const { return V4(x * o.x, y * o.y, z * o.z, w * o.w); }
    V4 operator*(T s) const { return V4(x * s, y * s, z * s, w * s); }
    V4 operator/(T s) const { return V4(x / s, y / s, z / s, w / s); }
    V4 &operator+=(V4 o) { x += o.x; y += o.y; z += o.z; w += o.w; return *this; }
};
typedef V4<float> float4;
typedef V4<half> half4;
static float4 fma(float4 a, float4 b, float4 c) {
    return float4(std::fma(a.x, b.x, c.x), std::fma(a.y, b.y, c.y), std::fma(a.z, b.z, c.z), std::fma(a.w, b.w, c.w));
}
template <class T> static T clamp(T v, T lo, T hi) { return v < lo ? lo : v > hi ? hi : v; }
namespace mem_flags { enum { mem_none, mem_threadgroup }; }

// The threads of a threadgroup are fibers on one OS thread (ucontext), switched round-robin at each barrier.
struct Bar { int size = 0, count = 0, gen = 0; };
static Bar tgbar, sgbar[32];
static ucontext_t sched_ctx, fib_ctx[1024];
static int cur_fiber, progress;
static float xs[32][32];
static int my_sg, my_lane;
static void wait(Bar &b) {
    int g = b.gen;
    if (++b.count == b.size) {
        b.count = 0;
        b.gen++;
        progress++;
        return;
    }
    while (b.gen == g) {
        int me = cur_fiber;
        swapcontext(&fib_ctx[me], &sched_ctx);
        my_sg = me / 32;
        my_lane = me % 32;
    }
}
static void threadgroup_barrier(int) { wait(tgbar); }
static float simd_shuffle_xor(float v, ushort mask) {
    xs[my_sg][my_lane] = v;
    wait(sgbar[my_sg]);
    float r = xs[my_sg][my_lane ^ mask];
    wait(sgbar[my_sg]);
    return r;
}
#ifndef AD_MAT
#define AD_MAT 0
#endif
static void simdgroup_barrier(int) { wait(sgbar[my_sg]); }
struct half2 { half x, y; half2() {} half2(half a, half b) : x(a), y(b) {} };
struct float2 {
    float x, y;
    float2() {}
    explicit float2(float a) : x(a), y(a) {}
    float2(float a, float b) : x(a), y(b) {}
    float2 operator*(float s) const { return float2(x * s, y * s); }
};
// SIMD-group matrices in Apple's layout: each lane two numbers, row `fm`, columns `fn` and `fn + 1`
static int coord_m() { int q = my_lane / 4; return (q & 4) + (my_lane / 2) % 4; }
static int coord_n() { int q = my_lane / 4; return (q & 2) * 2 + (my_lane % 2) * 2; }
template <class E> struct SgMat {
    E e;
    SgMat() {}
    explicit SgMat(float) { e = E(0, 0); }
    E &thread_elements() { return e; }
};
typedef SgMat<float2> simdgroup_float8x8;
typedef SgMat<half2> simdgroup_half8x8;
static float ma[32][64], mb[32][64];
template <class A, class B> static void simdgroup_multiply_accumulate(simdgroup_float8x8 &d, A &a, B &b, simdgroup_float8x8 &c) {
    int s = my_sg, m = coord_m(), n = coord_n();
    ma[s][m * 8 + n] = float(a.e.x), ma[s][m * 8 + n + 1] = float(a.e.y);
    mb[s][m * 8 + n] = float(b.e.x), mb[s][m * 8 + n + 1] = float(b.e.y);
    wait(sgbar[s]);
    float2 r = c.e;
    for (int k = 0; k < 8; k++) {
        r.x = std::fma(ma[s][m * 8 + k], mb[s][k * 8 + n], r.x);
        r.y = std::fma(ma[s][m * 8 + k], mb[s][k * 8 + n + 1], r.y);
    }
    wait(sgbar[s]);
    d.e = r;
}
#include "attndec.cpp.h"

#define NT ((AD_MAT ? 1 : AD_REP) * AD_NSG * 32)
struct Case { int nkv, n; float qs; };

static bool run_groups(int ngroups, int nt, void (*body)(int g, int tid)) {
    static std::vector<char> stacks(size_t(1024) << 17);
    static void (*B)(int, int);
    static int G;
    static std::vector<bool> *donep;
    B = body;
    for (int g = 0; g < ngroups; g++) {
        G = g;
        tgbar = Bar{nt};
        for (int s = 0; s < 32; s++) sgbar[s] = Bar{32};
        std::vector<bool> done(nt, false);
        donep = &done;
        for (int tid = 0; tid < nt; tid++) {
            getcontext(&fib_ctx[tid]);
            fib_ctx[tid].uc_stack.ss_sp = stacks.data() + (size_t(tid) << 17);
            fib_ctx[tid].uc_stack.ss_size = size_t(1) << 17;
            fib_ctx[tid].uc_link = &sched_ctx;
            makecontext(&fib_ctx[tid], (void (*)())+[] {
                int tid = cur_fiber;
                my_sg = tid / 32;
                my_lane = tid % 32;
                B(G, tid);
                (*donep)[tid] = true;
                progress++;
            }, 0);
        }
        int left = nt, idle = 0;
        while (left > 0) {
            int before = progress;
            for (int tid = 0; tid < nt; tid++) {
                if (done[tid]) continue;
                cur_fiber = tid;
                swapcontext(&sched_ctx, &fib_ctx[tid]);
                if (done[tid]) left--;
            }
            idle = progress == before ? idle + 1 : 0;
            if (idle > 2) {
                printf("deadlock in threadgroup %d\n", g);
                return false;
            }
        }
    }
    return true;
}

static struct Launch { const Case *cs; float *q; half4 *k, *v; float *p; void *o; int posb[2], sb; } L;
static int launched;

static int run(const Case &cs, std::mt19937 &rng, double &worst) {
    const int D = AD_HD;
    std::uniform_real_distribution<float> un(-1.0f, 1.0f);
    int nh = cs.nkv * AD_REP;
    std::vector<float> qkv(size_t(nh) * D + 2 * cs.nkv * D, NAN);
    for (int e = 0; e < nh * D; e++) qkv[e] = un(rng) * cs.qs;
    // the caches exactly `n` positions: a read past them fails under the address sanitizer
    std::vector<half> kc(size_t(cs.n) * cs.nkv * D), vc(kc.size());
    for (size_t e = 0; e < kc.size(); e++) {
        kc[e] = half(un(rng));
        vc[e] = half(un(rng));
    }
    std::vector<float> part(size_t(nh) * AD_NC * (D + 4), NAN);
#if AD_OUTH
    std::vector<half> out(size_t(nh) * D, half(NAN));
#else
    std::vector<float> out(size_t(nh) * D, NAN);
#endif
    float scale = 1.0f / std::sqrt(float(D));
    L = {&cs, qkv.data(), (half4 *)kc.data(), (half4 *)vc.data(), part.data(), out.data(), {cs.n - 1, cs.n}, as_type<int>(scale)};
#if AD_MAT
    bool ok = run_groups(cs.nkv * AD_NC / AD_NSG, NT, [](int g, int tid) {
        attn_decm(L.q, (half *)L.k, (half *)L.v, L.p, L.posb, L.cs->nkv, L.sb, uint(g), uint(tid / 32), uint(tid % 32));
    });
#else
    bool ok = run_groups(cs.nkv * AD_NC, NT, [](int g, int tid) {
        attn_dec(L.q, L.k, L.v, L.p, L.posb, L.cs->nkv, L.sb, uint(g), uint(tid), uint(tid / 32), uint(tid % 32));
    });
#endif
    ok = ok && run_groups(nh, AD_H4, [](int g, int tid) {
#if AD_OUTH
        attn_dec_merge(L.p, (half4 *)L.o, L.posb, uint(g), uint(tid));
#else
        attn_dec_merge(L.p, (float4 *)L.o, L.posb, uint(g), uint(tid));
#endif
    });
    if (!ok) return 1 << 20;
    // f32 out: the float error of the sums; half out: plus the output's rounding (|o| < 1)
    double bound = AD_OUTH ? 1e-3 : 2e-5;
    int bad = 0;
    for (int h = 0; h < nh; h++) {
        int kvh = h / AD_REP;
        const float *q = qkv.data() + size_t(h) * D;
        std::vector<double> s(cs.n);
        double mx = -INFINITY;
        for (int p = 0; p < cs.n; p++) {
            double d = 0.0;
            for (int e = 0; e < D; e++) d += double(q[e]) * double(kc[(size_t(p) * cs.nkv + kvh) * D + e]);
            s[p] = d * double(scale);
            mx = max(mx, s[p]);
        }
        double tot = 0.0;
        for (int p = 0; p < cs.n; p++) {
            s[p] = std::exp(s[p] - mx);
            tot += s[p];
        }
        for (int e = 0; e < D; e++) {
            double o = 0.0;
            for (int p = 0; p < cs.n; p++) o += s[p] * double(vc[(size_t(p) * cs.nkv + kvh) * D + e]);
            o /= tot;
            double got = double(out[size_t(h) * D + e]);
            double err = std::fabs(got - o);
            if (!(err <= bound)) {
                if (bad < 5) printf("  h %d e %d: %.8f, want %.8f\n", h, e, got, o);
                bad++;
            }
            if (!(err <= worst)) worst = std::isnan(err) ? INFINITY : err;
        }
    }
    return bad;
}

int main(int argc, char **argv) {
    std::mt19937 rng(2026);
    // nkv, n, query scale (8: peaked softmax); the token's own position is `n - 1`
    std::vector<Case> cases = {{1, 1, 1.0f},   {2, 1, 1.0f},   {2, 7, 8.0f},    {2, 100, 1.0f},  {1, 100, 8.0f},
                               {2, 333, 8.0f}, {2, 640, 1.0f}, {1, 1000, 8.0f}, {2, 2047, 1.0f}};
    bool quick = argc > 1 && strcmp(argv[1], "quick") == 0;
    if (!quick) {
        cases.push_back({2, 4000, 8.0f});
        cases.push_back({1, 4096, 1.0f});
        cases.push_back({1, 8000, 8.0f});
        cases.push_back({2, 8000, 1.0f});
    }
    int bad = 0;
    double worst = 0.0;
    for (const Case &cs : cases) {
        int b = run(cs, rng, worst);
        if (b) printf("attn dec: nkv %d n %d qs %g: %d wrong\n", cs.nkv, cs.n, cs.qs, b);
        bad += b;
    }
    printf("attn dec HD %d REP %d NSG %d U %d NC %d MINR %d OUTH %d MAT %d: %s, largest error %.3g\n", AD_HD, AD_REP, AD_NSG, AD_U,
           AD_NC, AD_MINR, AD_OUTH, AD_MAT, bad ? "FAIL" : "ok", worst);
    return bad ? 1 : 0;
}
