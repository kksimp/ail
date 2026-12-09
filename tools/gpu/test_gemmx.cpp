// Runs msl/gemmx.h's `gemm_mx` (std.gpu.55, the MLX-shaped float batched product) as C++ and compares every output with a
// double-precision product of the dequantised weights, written from the definition (not from the kernel). A threadgroup is
// 128 threads that meet at every `threadgroup_barrier`; a SIMD group is 32 of them. A SIMD-group matrix is held as Apple's
// layout: each lane owns two numbers, row `fm` and columns `fn`, `fn + 1` (MLX `BaseMMAFrag::get_coord`), so element loads,
// `thread_elements`, `simdgroup_load` and the stores are checked against the same layout; a product gathers the lanes'
// numbers at a SIMD-group barrier and each lane makes its own two outputs in float. The output buffer is NaN, larger than the
// product's slice (`ostride`, `obase`): every element of the slice must be written and nothing else. Run under
// `-fsanitize=address`, an out-of-range read or write fails. Prints the largest error against the bound; exit status 1 above it.
#include <barrier>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <thread>
#include <vector>
typedef unsigned int uint;
typedef unsigned long ulong;
typedef unsigned short ushort;
typedef unsigned char uchar;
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
    T &operator[](int i) { return (&x)[i]; }
};
template <class T> struct V4 {
    T x, y, z, w;
    V4() {}
    explicit V4(T a) : x(a), y(a), z(a), w(a) {}
    V4(T a, T b, T c, T d) : x(a), y(b), z(c), w(d) {}
    template <class U> explicit V4(V4<U> o) : x(T(o.x)), y(T(o.y)), z(T(o.z)), w(T(o.w)) {}
    T &operator[](int i) { return (&x)[i]; }
};
typedef V2<float> float2;
typedef V2<half> half2;
typedef V4<float> float4;
typedef V4<half> half4;
typedef V4<uchar> uchar4;
static uchar4 operator&(uchar4 a, uchar4 b) { return uchar4(uchar(a.x & b.x), uchar(a.y & b.y), uchar(a.z & b.z), uchar(a.w & b.w)); }
static uchar4 operator>>(uchar4 a, uchar4 b) { return uchar4(uchar(a.x >> b.x), uchar(a.y >> b.y), uchar(a.z >> b.z), uchar(a.w >> b.w)); }
static float4 fma(float4 a, float4 b, float4 c) {
    return float4(std::fma(a.x, b.x, c.x), std::fma(a.y, b.y, c.y), std::fma(a.z, b.z, c.z), std::fma(a.w, b.w, c.w));
}
using std::fma;
struct ulong2 {
    ulong x, y;
    ulong2(ulong a, ulong b) : x(a), y(b) {}
};
namespace mem_flags { enum { mem_none, mem_threadgroup }; }

// the threadgroup's barrier, each SIMD group's barrier and exchange
static std::barrier<> *tgbar;
static std::barrier<> *sgbar[4];
static float xa[4][64], xb[4][64], xc[4][64];
thread_local int my_sg, my_lane;
static void threadgroup_barrier(int) { tgbar->arrive_and_wait(); }
static void simdgroup_barrier(int) { sgbar[my_sg]->arrive_and_wait(); }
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
    sgbar[s]->arrive_and_wait();
    float r[2];
    for (int j = 0; j < 2; j++) {
        float acc = xc[s][m * 8 + n + j];
        for (int k = 0; k < 8; k++) acc = std::fma(xa[s][m * 8 + k], xb[s][k * 8 + n + j], acc);
        r[j] = acc;
    }
    sgbar[s]->arrive_and_wait();
    d.e.x = r[0];
    d.e.y = r[1];
}
#include "gemmx.cpp.h"

static ushort half_bits(float f) { return as_type<ushort>(half(f)); }
static ushort bf16_bits(float f) { return ushort(as_type<uint>(f) >> 16); }

struct Case { int rows, cols, group, ntok, sfmt, ostride, obase; bool hasb; };

static int run(const Case &cs, std::mt19937 &rng, double &worst) {
    std::uniform_int_distribution<int> byte(0, 255);
    std::uniform_real_distribution<float> un(-1.0f, 1.0f);
    int g = cs.cols / cs.group;
    std::vector<uchar> w(size_t(cs.rows) * cs.cols / 2);
    for (auto &v : w) v = uchar(byte(rng));
    std::vector<ushort> sc(size_t(cs.rows) * g), bi(sc.size());
    std::vector<double> scv(sc.size()), biv(sc.size());
    for (size_t i = 0; i < sc.size(); i++) {
        float s = 0.01f + 0.05f * std::fabs(un(rng)), b = -8.0f * s * (0.5f + 0.5f * un(rng));
        sc[i] = cs.sfmt == 1 ? bf16_bits(s) : half_bits(s);
        bi[i] = cs.sfmt == 1 ? bf16_bits(b) : half_bits(b);
        scv[i] = cs.sfmt == 1 ? double(as_type<float>(uint(sc[i]) << 16)) : double(as_type<half>(sc[i]));
        biv[i] = cs.sfmt == 1 ? double(as_type<float>(uint(bi[i]) << 16)) : double(as_type<half>(bi[i]));
    }
    std::vector<MX_XIN> x(size_t(cs.ntok) * cs.cols);
    for (auto &v : x) v = MX_XIN(2.0f * un(rng));
    std::vector<float> bias(cs.obase + cs.rows);
    for (auto &v : bias) v = un(rng);
    std::vector<float> out(size_t(cs.ntok) * cs.ostride, NAN);
    int nrt = (cs.rows + MX_BN - 1) / MX_BN, ntt = (cs.ntok + MX_BM - 1) / MX_BM;
    int hb = cs.hasb ? 1 : 0;
    for (int tg = 0; tg < nrt * ntt; tg++) {
        std::barrier<> tb(128);
        std::barrier<> s0(32), s1(32), s2(32), s3(32);
        tgbar = &tb;
        sgbar[0] = &s0; sgbar[1] = &s1; sgbar[2] = &s2; sgbar[3] = &s3;
        std::vector<std::thread> th;
        for (int tid = 0; tid < 128; tid++)
            th.emplace_back([&, tid] {
                my_sg = tid / 32;
                my_lane = tid % 32;
                gemm_mx(w.data(), sc.data(), bi.data(), x.data(), bias.data(), out.data(), cs.rows, cs.cols, cs.ntok, cs.group,
                        cs.sfmt, hb, cs.ostride, cs.obase, uint(tg), uint(tid), uint(tid / 32), uint(tid % 32));
            });
        for (auto &t : th) t.join();
    }
    // the bound: weights rounded to half (2^-11 of each) and, unless MX_XF or MX_XH, the activations too
    double rel = (MX_XF || MX_XH) ? 1.0e-3 : 2.0e-3;
    int bad = 0;
    for (int t = 0; t < cs.ntok; t++)
        for (int c = 0; c < cs.ostride; c++) {
            float got = out[size_t(t) * cs.ostride + c];
            int r = c - cs.obase;
            if (r < 0 || r >= cs.rows) {
                if (!std::isnan(got)) bad++;
                continue;
            }
            double s = cs.hasb ? double(bias[cs.obase + r]) : 0.0, mag = std::fabs(s);
            for (int k = 0; k < cs.cols; k++) {
                uchar by = w[size_t(r) * cs.cols / 2 + k / 2];
                int q = k % 2 ? by >> 4 : by & 15;
                size_t gi = size_t(r) * g + k / cs.group;
                double wv = scv[gi] * q + biv[gi], term = wv * double(x[size_t(t) * cs.cols + k]);
                s += term;
                mag += std::fabs(term);
            }
            double err = std::fabs(double(got) - s) / (mag + 1e-9);
            if (!(err <= rel)) bad++;
            if (err > worst || std::isnan(err)) worst = std::isnan(err) ? INFINITY : err;
        }
    return bad;
}

int main() {
    std::mt19937 rng(1234);
    const Case cases[] = {
        {70, 128, 64, 37, 0, 70, 0, true},
        {64, 192, 32, 64, 1, 64, 0, false},
        {130, 256, 64, 5, 0, 200, 40, true},
        {33, 64, 64, 70, 1, 40, 3, true},
        {200, 128, 32, 130, 0, 200, 0, true},
    };
    double worst = 0.0;
    int bad = 0;
    for (const Case &cs : cases) {
        if (cs.cols % MX_BK) continue;
        bad += run(cs, rng, worst);
    }
    printf("gemm_mx BM %d BN %d BK %d hmma %d xf %d sgl %d db %d pf %d xh %d order %d: worst %.3e, %d bad\n", MX_BM, MX_BN, MX_BK,
           MX_HMMA, MX_XF, MX_SGL, MX_DB, MX_PF, MX_XH, MF_ORDER, worst, bad);
    return bad ? 1 : 0;
}
