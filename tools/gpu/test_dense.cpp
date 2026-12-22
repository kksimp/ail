// Runs msl/dense.h (std.gpu.68) as C++ and compares every output with double-precision references written from the
// definition. A threadgroup is 128 threads (32 for `dense_probs`) that meet at every `threadgroup_barrier`; a SIMD group is 32
// of them, each lane holding two numbers of an 8 x 8 matrix (row `coord_m()`, columns `coord_n()` and the next), Apple's
// layout, as in test_gemmx.cpp. `out` is NaN and larger than the product's slice: every element of the slice must be written
// and nothing else. test_dense.sh builds it under the address sanitizer for each kind and tile. Exit status 1 past a bound.
#include <algorithm>
#include <barrier>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <thread>
#include <vector>
typedef unsigned int uint;
typedef unsigned short ushort;
typedef _Float16 half;
#define kernel
#define device
#define constant const
#define threadgroup
template <class T, class U> static T as_type(U u) { T t; static_assert(sizeof(T) == sizeof(U), "size"); memcpy(&t, &u, sizeof t); return t; }
template <class T> struct V2 {
    T x, y;
    V2() {}
    V2(T a, T b) : x(a), y(b) {}
};
template <class T> struct V4 {
    T x, y, z, w;
    V4() {}
    explicit V4(T a) : x(a), y(a), z(a), w(a) {}
    V4(T a, T b, T c, T d) : x(a), y(b), z(c), w(d) {}
    template <class U> explicit V4(V4<U> o) : x(T(o.x)), y(T(o.y)), z(T(o.z)), w(T(o.w)) {}
};
typedef V2<float> float2;
typedef V4<float> float4;
typedef V4<half> half4;
typedef V4<uint> uint4;
typedef V4<ushort> ushort4;
typedef float4 packed_float4;
typedef ushort4 packed_ushort4;
static uint4 operator<<(uint4 a, uint b) { return uint4(a.x << b, a.y << b, a.z << b, a.w << b); }
struct ulong2 {
    unsigned long x, y;
    ulong2(unsigned long a, unsigned long b) : x(a), y(b) {}
};
using std::exp;
using std::fabs;
using std::fma;
using std::max;
namespace mem_flags { enum { mem_none, mem_threadgroup }; }

static std::barrier<> *tgbar;
static std::barrier<> *sgbar[4];
static float xa[4][64], xb[4][64];
thread_local int my_sg, my_lane;
static void threadgroup_barrier(int) { tgbar->arrive_and_wait(); }
[[maybe_unused]] static void simdgroup_barrier(int) { sgbar[my_sg]->arrive_and_wait(); }
static int coord_m() { int l = my_lane, q = l / 4; return (q & 4) + (l / 2) % 4; }
static int coord_n() { int l = my_lane, q = l / 4; return (q & 2) * 2 + (l % 2) * 2; }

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
template <class T> static void simdgroup_load(SgMat<T> &m, const T *src, long ld, ulong2 o = ulong2(0, 0), bool tr = false) {
    int r = coord_m(), c = coord_n();
    m.e.x = tr ? src[(o.y + c) * ld + o.x + r] : src[(o.y + r) * ld + o.x + c];
    m.e.y = tr ? src[(o.y + c + 1) * ld + o.x + r] : src[(o.y + r) * ld + o.x + c + 1];
}
template <class T> static void simdgroup_store(const SgMat<T> &m, T *dst, long ld) {
    int r = coord_m(), c = coord_n();
    dst[r * ld + c] = m.e.x;
    dst[r * ld + c + 1] = m.e.y;
}
template <class A, class B> static void simdgroup_multiply_accumulate(SgMat<float> &d, const A &a, const B &b, const SgMat<float> &c) {
    int s = my_sg, m = coord_m(), n = coord_n();
    xa[s][m * 8 + n] = float(a.e.x);
    xa[s][m * 8 + n + 1] = float(a.e.y);
    xb[s][m * 8 + n] = float(b.e.x);
    xb[s][m * 8 + n + 1] = float(b.e.y);
    sgbar[s]->arrive_and_wait();
    float r[2] = {c.e.x, c.e.y};
    for (int j = 0; j < 2; j++)
        for (int k = 0; k < 8; k++) r[j] = std::fma(xa[s][m * 8 + k], xb[s][k * 8 + n + j], r[j]);
    sgbar[s]->arrive_and_wait();
    d.e = float2(r[0], r[1]);
}
#include "dense.cpp.h"

static double gelu(double x) { return 0.5 * x * std::erfc(-x / std::sqrt(2.0)); }

struct Case { int rows, cols, ntok, wat, ostride, obase; bool hasb, add = false; };

static int product(const Case &cs, std::mt19937 &rng, double &worst) {
    std::uniform_real_distribution<float> un(-1.0f, 1.0f);
    std::vector<ushort> w(size_t(cs.wat) + size_t(cs.rows) * cs.cols);  // ends with the last weight: a read past it fails
    std::vector<double> wv(w.size());
    for (size_t i = 0; i < w.size(); i++) {
        float v = un(rng);
        if (DN_BF16 && !DN_HALF && i % 7 == 0) v *= 1.0e-12f;  // far below half precision
        w[i] = DN_BF16 ? ushort(as_type<uint>(v) >> 16) : as_type<ushort>(half(v));
        wv[i] = DN_BF16 ? double(as_type<float>(uint(w[i]) << 16)) : double(as_type<half>(w[i]));
    }
    std::vector<float> x(size_t(cs.ntok) * cs.cols), bias(cs.rows);
    for (auto &v : x) v = 2.0f * un(rng);
    for (auto &v : bias) v = un(rng);
    if (DN_BF16 && !DN_HALF)  // and activations beyond it
        for (int t = 0; t < cs.ntok; t++) x[size_t(t) * cs.cols + t % cs.cols] = 1.0e6f * un(rng);
    std::vector<float> out(size_t(cs.ntok) * cs.ostride, NAN);
    std::vector<double> was(out.size(), 0.0);  // what an adding product finds in its slice
    if (cs.add)
        for (size_t i = 0; i < out.size(); i++) {
            int r = int(i % size_t(cs.ostride)) - cs.obase;
            if (r >= 0 && r < cs.rows) was[i] = out[i] = 4.0f * un(rng);
        }
    int groups = (cs.rows + DN_BN - 1) / DN_BN * ((cs.ntok + DN_BM - 1) / DN_BM);
    int hb = cs.hasb ? 1 : 0;
    for (int tg = 0; tg < groups; tg++) {
        std::barrier<> tb(128), s0(32), s1(32), s2(32), s3(32);
        tgbar = &tb;
        sgbar[0] = &s0; sgbar[1] = &s1; sgbar[2] = &s2; sgbar[3] = &s3;
        std::vector<std::thread> th;
        for (int tid = 0; tid < 128; tid++)
            th.emplace_back([&, tid] {
                my_sg = tid / 32;
                my_lane = tid % 32;
                dense_gemm(w.data(), x.data(), bias.data(), out.data(), cs.rows, cs.cols, cs.ntok, cs.wat, hb, cs.ostride, cs.obase, cs.add ? 1 : 0,
                           uint(tg), uint(tid), uint(tid / 32), uint(tid % 32));
            });
        for (auto &t : th) t.join();
    }
    double rel = DN_HALF ? 2.0e-3 : 2.0e-6;
    int bad = 0;
    for (int t = 0; t < cs.ntok; t++)
        for (int c = 0; c < cs.ostride; c++) {
            float got = out[size_t(t) * cs.ostride + c];
            int r = c - cs.obase;
            if (r < 0 || r >= cs.rows) {
                if (!std::isnan(got)) bad++;
                continue;
            }
            double s = cs.hasb ? double(bias[r]) : 0.0, mag = std::fabs(s) + (DN_GELU ? 1.0 : 0.0);
            for (int k = 0; k < cs.cols; k++) {
                double term = wv[size_t(cs.wat) + size_t(r) * cs.cols + k] * double(x[size_t(t) * cs.cols + k]);
                s += term;
                mag += std::fabs(term);
            }
            if (DN_GELU) s = gelu(s);
            s += was[size_t(t) * cs.ostride + c];
            mag += std::fabs(was[size_t(t) * cs.ostride + c]);
            double err = std::fabs(double(got) - s) / (mag + 1e-30);
            if (!(err <= rel)) bad++;
            if (!(err <= worst)) worst = std::isnan(err) ? INFINITY : err;
        }
    return bad;
}

static int gelus() {
    int bad = 0;
    double worst = 0.0;
    for (int i = -40000; i <= 40000; i++) {
        float x = i * 0.0005f, y[1];
        dense_gelu(&x, y, 1, 0);
        double err = std::fabs(double(y[0]) - gelu(x)) / std::fmax(1.0, std::fabs(x));
        worst = std::fmax(worst, err);
        if (!(err <= 1.5e-7)) bad++;
    }
    printf("dense_gelu: worst %.3e, %d bad\n", worst, bad);
    return bad;
}

static int probs(int nq, int nk, int hd, int nh, int h, float scale, std::mt19937 &rng) {
    std::uniform_real_distribution<float> un(-1.0f, 1.0f);
    int c = nh * hd;
    std::vector<float> q(size_t(nq) * c), k(size_t(nk) * c), out(size_t(nq) * nk, NAN);
    for (auto &v : q) v = 3.0f * un(rng);
    for (auto &v : k) v = 3.0f * un(rng);
    for (int g = 0; g < nq; g++) {
        std::barrier<> tb(32);
        tgbar = &tb;
        std::vector<std::thread> th;
        for (int l = 0; l < 32; l++)
            th.emplace_back([&, l] {
                dense_probs(q.data(), k.data(), out.data(), nk, hd, as_type<int>(scale), c, h * hd, c, h * hd, uint(l), uint(g));
            });
        for (auto &t : th) t.join();
    }
    int bad = 0;
    double worst = 0.0;
    for (int t = 0; t < nq; t++) {
        std::vector<double> s(nk);
        double m = -INFINITY, sum = 0.0;
        for (int p = 0; p < nk; p++) {
            for (int i = 0; i < hd; i++) s[p] += double(q[size_t(t) * c + h * hd + i]) * k[size_t(p) * c + h * hd + i];
            s[p] *= scale;
            m = std::fmax(m, s[p]);
        }
        for (double &v : s) sum += v = std::exp(v - m);
        for (int p = 0; p < nk; p++) {
            double err = std::fabs(out[size_t(t) * nk + p] - s[p] / sum);
            if (!(err <= 1.0e-4)) bad++;
            worst = std::fmax(worst, err);
        }
    }
    printf("dense_probs %d x %d, head %d of %d x %d: worst %.3e, %d bad\n", nq, nk, h, nh, hd, worst, bad);
    return bad;
}

int main() {
    std::mt19937 rng(1234);
    const Case cases[] = {
        {70, 128, 37, 0, 70, 0, true}, {64, 96, 32, 1, 64, 0, false}, {130, 77, 5, 3, 200, 40, true},
        {33, 30, 70, 5, 40, 3, true},  {1, 1, 1, 0, 1, 0, true},      {200, 66, 9, 2, 200, 0, true},
        {70, 40, 37, 1, 75, 3, true, true}, {130, 33, 6, 0, 130, 0, false, true},
    };
    double worst = 0.0;
    int bad = 0;
    for (const Case &cs : cases) bad += product(cs, rng, worst);
    printf("dense_gemm bf16 %d half %d gelu %d tile %d x %d wm %d sg %d: worst %.3e, %d bad\n", DN_BF16, DN_HALF, DN_GELU, DN_BM, DN_BN,
           DN_WM, DN_SG, worst, bad);
    if (DN_GELU) {
        bad += gelus();
        bad += probs(3, 150, 64, 4, 2, 0.125f, rng);
        bad += probs(2, 20, 40, 2, 0, 0.5f, rng);
        bad += probs(1, 1, 8, 1, 0, 1.0f, rng);
    }
    return bad ? 1 : 0;
}
