// Runs msl/flashmx.h's `attn_flash_mx` (std.gpu.55, the MLX-shaped flash attention of prefill) as C++ and compares each token and
// head's attention with a double-precision reference written from the definition (not from the kernel): causal softmax of
// `q . k * scale` over the positions up to the token's own, times the values. A threadgroup is `FM_NSG * 32` threads that meet
// at every `threadgroup_barrier`; a SIMD group is 32 of them. A SIMD-group matrix is held in Apple's layout: each lane owns two
// numbers, row `fm` and columns `fn`, `fn + 1` (MLX `BaseMMAFrag::get_coord`), so `thread_elements`, `simdgroup_load` (also
// transposed) and the products are checked against the same layout; `simd_shuffle_xor` exchanges the lanes' numbers at a
// SIMD-group barrier. The caches hold exactly the batch's positions and the queries exactly `ntok` rows, the output and the parts
// start as NaN: under `-fsanitize=address` an out-of-range read fails, and every output must be written. With more than one part
// the parts are added as `attn_merge_tok` adds them. Prints the largest error; exit status 1 above the bound.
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
#define kernel
#define device
#define constant const
#define threadgroup
template <class T, class U> static T as_type(U u) { T t; static_assert(sizeof(T) == sizeof(U), "size"); memcpy(&t, &u, sizeof t); return t; }
template <class T> struct V2 {
    T x, y;
    V2() {}
    explicit V2(T a) : x(a), y(a) {}
    V2(T a, T b) : x(a), y(b) {}
    template <class U> explicit V2(V2<U> o) : x(T(o.x)), y(T(o.y)) {}
    T &operator[](int i) { return (&x)[i]; }
    V2 operator*(T s) const { return V2(x * s, y * s); }
};
typedef V2<float> float2;
typedef V2<half> half2;
struct alignas(16) uint4 {
    uint x, y, z, w;
    uint4() {}
    explicit uint4(uint a) : x(a), y(a), z(a), w(a) {}
};
struct ulong2 {
    ulong x, y;
    ulong2(ulong a, ulong b) : x(a), y(b) {}
};
using std::exp2;
namespace mem_flags { enum { mem_none, mem_threadgroup }; }

// The threads of a threadgroup are fibers on one OS thread (ucontext), switched round-robin at each barrier: a barrier holds a
// fiber until all of its group have arrived. A pass of the fibers with no barrier opened and none finished is a deadlock.
struct Bar { int size = 0, count = 0, gen = 0; };
static Bar tgbar, sgbar[8];
static ucontext_t sched_ctx, fib_ctx[256];
static int cur_fiber, progress;
static float xa[8][64], xb[8][64], xc[8][64], xs[8][32];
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
static void simdgroup_barrier(int) { wait(sgbar[my_sg]); }
static int coord_m() { int l = my_lane, q = l / 4; return (q & 4) + (l / 2) % 4; }
static int coord_n() { int l = my_lane, q = l / 4; return (q & 2) * 2 + (l % 2) * 2; }
static float simd_shuffle_xor(float v, ushort mask) {
    xs[my_sg][my_lane] = v;
    simdgroup_barrier(0);
    float r = xs[my_sg][my_lane ^ mask];
    simdgroup_barrier(0);
    return r;
}

template <class T> struct SgMat {
    V2<T> e;
    SgMat() {}
    explicit SgMat(T d) {
        int m = coord_m(), n = coord_n();
        e.x = m == n ? d : T(0);
        e.y = m == n + 1 ? d : T(0);
    }
    V2<T> &thread_elements() { return e; }
};
typedef SgMat<float> simdgroup_float8x8;
typedef SgMat<half> simdgroup_half8x8;

template <class T, class P> static void simdgroup_load(SgMat<T> &m, const P *src, long ld, ulong2 o = ulong2(0, 0), bool tr = false) {
    int r = coord_m(), c = coord_n();
    for (int j = 0; j < 2; j++) m.e[j] = tr ? T(src[(o.y + c + j) * ld + o.x + r]) : T(src[(o.y + r) * ld + o.x + c + j]);
}
template <class A, class B, class C> static void simdgroup_multiply_accumulate(SgMat<float> &d, const A &a, const B &b, const C &c) {
    int s = my_sg, m = coord_m(), n = coord_n();
    for (int j = 0; j < 2; j++) {
        xa[s][m * 8 + n + j] = float(j ? a.e.y : a.e.x);
        xb[s][m * 8 + n + j] = float(j ? b.e.y : b.e.x);
        xc[s][m * 8 + n + j] = float(j ? c.e.y : c.e.x);
    }
    simdgroup_barrier(0);
    float r[2];
    for (int j = 0; j < 2; j++) {
        float acc = xc[s][m * 8 + n + j];
        for (int k = 0; k < 8; k++) acc = std::fma(xa[s][m * 8 + k], xb[s][k * 8 + n + j], acc);
        r[j] = acc;
    }
    simdgroup_barrier(0);
    d.e.x = r[0];
    d.e.y = r[1];
}
#include "flashmx.cpp.h"

// with FM_WIN, `win` (0: none), and `nk` above 0 the non-causal form: `nk` key positions, `pos0` `nk - 1`, `span` `nk`, one part
struct Case { int nkv, rep, pos0, ntok, nc, win = 0, nk = 0; };

static int run(const Case &cs, std::mt19937 &rng, double &worst) {
    const int D = FM_D;
    std::uniform_real_distribution<float> un(-1.0f, 1.0f);
    int nh = cs.nkv * cs.rep, full = cs.nk ? cs.nk : cs.pos0 + cs.ntok, qstride = nh * D + 2 * cs.nkv * D;
    std::vector<float> qkv(size_t(cs.ntok) * qstride, NAN);
    for (int t = 0; t < cs.ntok; t++)
        for (int e = 0; e < nh * D; e++) qkv[size_t(t) * qstride + e] = un(rng);
    // the caches exactly the batch's positions: a read past them fails under the address sanitizer
    std::vector<half> kc(size_t(full) * cs.nkv * D), vc(kc.size());
    for (size_t e = 0; e < kc.size(); e++) {
        kc[e] = half(un(rng));
        vc[e] = half(un(rng));
    }
    std::vector<float> out(size_t(cs.ntok) * nh * D, NAN);
    std::vector<float> part(size_t(cs.ntok) * nh * cs.nc * (D + 4), NAN);
    float scale = 1.0f / std::sqrt(float(D));
    int sb = as_type<int>(scale);
    int span = cs.nk ? cs.nk : ((full + cs.nc - 1) / cs.nc + FM_BK - 1) / FM_BK * FM_BK;
    int nrb = (cs.ntok * cs.rep + FM_RPT - 1) / FM_RPT;
    int ngroups = cs.nkv * nrb * cs.nc;
    static std::vector<char> stacks(size_t(FM_NT) << 18);
    static struct Launch { const Case *cs; float *q; half *k, *v; float *o, *p; int sb, qs, span, g; } L;
    L = {&cs, qkv.data(), kc.data(), vc.data(), out.data(), part.data(), sb, qstride, span, 0};
    for (int g = 0; g < ngroups; g++) {
        L.g = g;
        tgbar = Bar{FM_NT};
        for (int s = 0; s < FM_NSG; s++) sgbar[s] = Bar{32};
        std::vector<bool> done(FM_NT, false);
        static std::vector<bool> *donep;
        donep = &done;
        for (int tid = 0; tid < FM_NT; tid++) {
            getcontext(&fib_ctx[tid]);
            fib_ctx[tid].uc_stack.ss_sp = stacks.data() + (size_t(tid) << 18);
            fib_ctx[tid].uc_stack.ss_size = size_t(1) << 18;
            fib_ctx[tid].uc_link = &sched_ctx;
            makecontext(&fib_ctx[tid], (void (*)())+[] {
                int tid = cur_fiber;
                my_sg = tid / 32;
                my_lane = tid % 32;
                const Case &c = *L.cs;
                attn_flash_mx(L.q, L.k, L.v, L.o, L.p, c.pos0, c.ntok, c.nkv, c.rep, L.sb, L.qs, c.nc, L.span,
#if FM_WIN
                              c.win,
#endif
                              uint(L.g), uint(tid), uint(tid / 32), uint(tid % 32));
                (*donep)[tid] = true;
                progress++;
            }, 0);
        }
        int left = FM_NT, idle = 0;
        while (left > 0) {
            int before = progress;
            for (int tid = 0; tid < FM_NT; tid++) {
                if (done[tid]) continue;
                cur_fiber = tid;
                swapcontext(&sched_ctx, &fib_ctx[tid]);
                if (done[tid]) left--;
            }
            idle = progress == before ? idle + 1 : 0;
            if (idle > 2) {
                printf("deadlock in threadgroup %d\n", g);
                return 1 << 20;
            }
        }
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
    // the queries rounded to half with FM_QH or FM_QT
    double bound = FM_QH || FM_QT ? 2e-3 : 2e-5;
    int bad = 0;
    for (int t = 0; t < cs.ntok; t++)
        for (int h = 0; h < nh; h++) {
            int kvh = h / cs.rep, n = cs.nk ? cs.nk : cs.pos0 + t + 1;
            // the positions this query sees: `first ..< n`
            int first = 0;
            if (cs.win > 0) {
                first = max(0, t - cs.win);
                n = min(n, t + cs.win + 1);
            }
            const float *q = qkv.data() + size_t(t) * qstride + h * D;
            std::vector<double> s(n);
            double mx = -INFINITY;
            for (int p = first; p < n; p++) {
                double d = 0.0;
                for (int e = 0; e < D; e++) d += double(q[e]) * double(kc[(size_t(p) * cs.nkv + kvh) * D + e]);
                s[p] = d * double(scale);
                mx = max(mx, s[p]);
            }
            double tot = 0.0;
            for (int p = first; p < n; p++) {
                s[p] = std::exp(s[p] - mx);
                tot += s[p];
            }
            for (int e = 0; e < D; e++) {
                double o = 0.0;
                for (int p = first; p < n; p++) o += s[p] * double(vc[(size_t(p) * cs.nkv + kvh) * D + e]);
                if (tot > 0.0) o /= tot;
                double got = out[(size_t(t) * nh + h) * D + e];
                double err = std::fabs(got - o);
                if (!(err <= bound)) {
                    if (bad < 5) printf("  t %d h %d e %d: %.8f, want %.8f\n", t, h, e, got, o);
                    bad++;
                }
                if (!(err <= worst)) worst = std::isnan(err) ? INFINITY : err;
            }
        }
    return bad;
}

int main() {
    std::mt19937 rng(2026);
    Case cases[] = {
        {1, 1, 0, 1, 1},    {2, 6, 0, 64, 1},  {2, 6, 0, 13, 1},  {2, 6, 37, 21, 1}, {2, 6, 300, 64, 1}, {1, 4, 5, 3, 1},
        {2, 6, 300, 64, 3}, {2, 6, 520, 9, 5}, {4, 2, 70, 30, 2}, {2, 1, 129, 40, 4}, {1, 8, 0, 64, 2}, {3, 3, 1000, 17, 7},
        {2, 6, 0, 1, 1},    {1, 7, 3, 5, 1},
    };
    int bad = 0;
    double worst = 0.0;
#if FM_WIN
    // nkv, rep, pos0, ntok, nc, win, nk
    Case windowed[] = {
        {2, 2, 374, 375, 1, 128, 375}, {2, 2, 374, 375, 1, 0, 375}, {2, 6, 0, 64, 1, 5, 0},   {2, 6, 300, 64, 3, 17, 0},
        {1, 4, 199, 200, 1, 16, 200},  {2, 2, 99, 130, 1, 8, 100},  {1, 1, 0, 1, 1, 128, 0}, {2, 6, 113, 64, 1, 128, 114},
    };
    for (const Case &cs : windowed) {
        int b = run(cs, rng, worst);
        if (b) printf("flash mx: win %d nk %d nkv %d rep %d pos0 %d ntok %d nc %d: %d wrong\n", cs.win, cs.nk, cs.nkv, cs.rep,
                      cs.pos0, cs.ntok, cs.nc, b);
        bad += b;
    }
#endif
    for (const Case &cs : cases) {
        int b = run(cs, rng, worst);
        if (b) printf("flash mx: nkv %d rep %d pos0 %d ntok %d nc %d: %d wrong\n", cs.nkv, cs.rep, cs.pos0, cs.ntok, cs.nc, b);
        bad += b;
    }
    printf("flash mx D %d BK %d TR %d NSG %d PF %d QH %d KF %d QT %d: %s, largest error %.3g\n", FM_D, FM_BK, FM_TR, FM_NSG, FM_PF,
           FM_QH, FM_KF, FM_QT, bad ? "FAIL" : "ok", worst);
    return bad ? 1 : 0;
}
