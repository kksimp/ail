// Runs msl/gemmx.h's `gemm_mx` (std.gpu.55, the MLX-shaped float batched product) as C++ and compares every output with a
// double-precision product of the dequantised weights, written from the definition (not from the kernel). A threadgroup is
// 128 threads that meet at every `threadgroup_barrier`; a SIMD group is 32 of them. A SIMD-group matrix is held as Apple's
// layout: each lane owns two numbers, row `fm` and columns `fn`, `fn + 1` (MLX `BaseMMAFrag::get_coord`), so element loads,
// `thread_elements`, `simdgroup_load` and the stores are checked against the same layout; a product gathers the lanes'
// numbers at a SIMD-group barrier and each lane makes its own two outputs in float. The output buffer is NaN, larger than the
// product's slice (`ostride`, `obase`): every element of the slice must be written and nothing else. Run under
// `-fsanitize=address`, an out-of-range read or write fails. Prints the largest error against the bound; exit status 1 above it.
// With MX_GLU the reference is the SwiGLU of the gate row r and the up row rows + r; with MX_RES `res` plus the product. With
// the environment's MX_DUMP=FILE (and MX_DUMP_ROWS) it runs one fixed case and writes its outputs and `res` as f32 to FILE, so
// test_gemmx.sh can check the fused epilogues' bits against the plain kernel's outputs followed by the separate passes.
#include <barrier>
#include <cstdlib>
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
typedef V4<signed char> char4;
typedef V4<signed char> packed_char4;
typedef V4<uchar> packed_uchar4;
typedef V4<uint> uint4;
typedef V2<ushort> ushort2;
static uchar4 operator&(uchar4 a, uchar4 b) { return uchar4(uchar(a.x & b.x), uchar(a.y & b.y), uchar(a.z & b.z), uchar(a.w & b.w)); }
static uchar4 operator>>(uchar4 a, uchar4 b) { return uchar4(uchar(a.x >> b.x), uchar(a.y >> b.y), uchar(a.z >> b.z), uchar(a.w >> b.w)); }
static float4 fma(float4 a, float4 b, float4 c) {
    return float4(std::fma(a.x, b.x, c.x), std::fma(a.y, b.y, c.y), std::fma(a.z, b.z, c.z), std::fma(a.w, b.w, c.w));
}
static float4 operator*(float a, float4 b) { return float4(a * b.x, a * b.y, a * b.z, a * b.w); }
static float4 operator+(float4 a, float4 b) { return float4(a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w); }
static float4 operator-(float4 a, float s) { return float4(a.x - s, a.y - s, a.z - s, a.w - s); }
static float4 operator*(float4 a, float s) { return float4(a.x * s, a.y * s, a.z * s, a.w * s); }
using std::fma;
struct ulong2 {
    ulong x, y;
    ulong2(ulong a, ulong b) : x(a), y(b) {}
};
namespace mem_flags { enum { mem_none, mem_threadgroup }; }

// the threadgroup's barrier, each SIMD group's barrier and exchange
static std::barrier<> *tgbar;
static std::barrier<> *sgbar[8];
static float xa[8][64], xb[8][64], xc[8][64];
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

#if MX_G
static double half_at(const uchar *p) {
    ushort h;
    memcpy(&h, p, 2);
    return double(as_type<half>(h));
}
// The byte offsets of the scale and the minimum (halves) in a block of each GGUF format, -1 for none.
static void scale_at(int &d, int &m) {
    d = 0; m = -1;
    if (MX_FMT == 4 || MX_FMT == 5 || MX_FMT == 41 || MX_FMT == 51) m = 2;
    if (MX_FMT == 2) { d = 80; m = 82; }
    if (MX_FMT == 3) d = 108;
    if (MX_FMT == 6) d = 208;
    if (MX_FMT == 16 || MX_FMT == 17) d = -1;
}
// Weight `i` of the block at `b`, from ggml's `dequantize_row_*` (ggml-quants.c), a weight at a time.
static double block_weight(const uchar *b, int i) {
    int dp, mp;
    scale_at(dp, mp);
    double d = dp < 0 ? 0.0 : half_at(b + dp), m = mp < 0 ? 0.0 : half_at(b + mp);
    int j = i / 32, l = i % 32;
    if (MX_FMT == 4 || MX_FMT == 5) {
        // get_scale_min_k4
        const uchar *t = b + 4;
        int sj = j < 4 ? t[j] & 63 : (t[8 + j - 4] & 15) | ((t[j - 4] >> 6) << 4);
        int mj = j < 4 ? t[4 + j] & 63 : (t[8 + j - 4] >> 4) | ((t[j] >> 6) << 4);
        const uchar *q = b + (MX_FMT == 4 ? 16 : 48);
        int v = (q[i / 64 * 32 + l] >> (i % 64 / 32 * 4)) & 15;
        if (MX_FMT == 5) v += ((b[16 + l] >> j) & 1) * 16;
        return d * sj * v - m * mj;
    }
    if (MX_FMT == 6) {
        int v = (b[i / 128 * 64 + i % 64] >> (i % 128 / 64 * 4)) & 15;
        v |= ((b[128 + i / 128 * 32 + l] >> (2 * (j % 4))) & 3) << 4;
        return d * (signed char)b[192 + i / 16] * (v - 32);
    }
    if (MX_FMT == 3) {
        int n = i / 16;
        int sc = (n < 8 ? b[96 + n] & 15 : b[96 + n - 8] >> 4) | (((b[104 + n % 4] >> (2 * (n / 4))) & 3) << 4);
        int v = (b[32 + i / 128 * 32 + l] >> (2 * (j % 4))) & 3;
        return d * (sc - 32) * (v - (((b[l] >> j) & 1) ? 0 : 4));
    }
    if (MX_FMT == 2) {
        int v = (b[16 + i / 128 * 32 + l] >> (2 * (j % 4))) & 3;
        return d * (b[i / 16] & 15) * v - m * (b[i / 16] >> 4);
    }
    if (MX_FMT == 16) return half_at(b + 2 * i);
    if (MX_FMT == 17) return double(as_type<float>((uint(b[2 * i + 1]) << 24) | (uint(b[2 * i]) << 16)));
    const uchar *q = b + MX_BLK - 16;
    int v = i < 16 ? q[i] & 15 : q[i - 16] >> 4;
    if (MX_FMT == 50 || MX_FMT == 51) v |= ((q[i / 8 - 4] >> (i % 8)) & 1) << 4;
    if (MX_FMT == 40) v -= 8;
    if (MX_FMT == 50) v -= 16;
    return d * v + m;
}
#endif

struct Case { int rows, cols, group, ntok, sfmt, ostride, obase; bool hasb; };

static int run(const Case &cs, std::mt19937 &rng, double &worst, const char *dump = nullptr) {
    std::uniform_int_distribution<int> byte(0, 255);
    std::uniform_real_distribution<float> un(-1.0f, 1.0f);
    int g = cs.cols / cs.group;
    int wrows = (MX_GLU ? 2 : 1) * cs.rows;
#if MX_FMT == 8
    // Q8_0 blocks: a half scale, then 32 i8 weights
    std::vector<uchar> w(size_t(wrows) * (cs.cols / 32) * 34);
    for (auto &v : w) v = uchar(byte(rng));
    for (size_t at = 0; at < w.size(); at += 34) {
        ushort d = half_bits(0.001f + 0.01f * std::fabs(un(rng)));
        memcpy(&w[at], &d, 2);
    }
#elif MX_G
    std::vector<uchar> w(size_t(wrows) * (cs.cols / MX_BLKN) * MX_BLK);
    for (auto &v : w) v = uchar(byte(rng));
    for (size_t at = 0; at < w.size(); at += MX_BLK) {
        int dp, mp;
        scale_at(dp, mp);
        ushort d = half_bits((MX_FMT >= 40 ? 0.05f : 0.002f) * un(rng)), m = half_bits((MX_FMT >= 40 ? 0.3f : 0.01f) * un(rng));
        if (dp >= 0) memcpy(&w[at + dp], &d, 2);
        if (mp >= 0) memcpy(&w[at + mp], &m, 2);
        for (int k = 0; dp < 0 && k < 32; k++) {
            ushort h = MX_FMT == 16 ? half_bits(un(rng)) : bf16_bits(un(rng));
            memcpy(&w[at + 2 * k], &h, 2);
        }
    }
#else
    std::vector<uchar> w(size_t(wrows) * cs.cols / 2);
    for (auto &v : w) v = uchar(byte(rng));
#endif
    std::vector<ushort> sc(size_t(wrows) * g), bi(sc.size());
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
    std::vector<float> bias(cs.obase + wrows);
    for (auto &v : bias) v = un(rng);
    std::vector<float> res(size_t(cs.ntok) * cs.ostride);
    for (auto &v : res) v = 4.0f * un(rng);
    std::vector<MX_OT> out(size_t(cs.ntok) * cs.ostride, MX_OT(NAN));
    int nrt = (cs.rows + MX_OR - 1) / MX_OR, ntt = (cs.ntok + MX_BM - 1) / MX_BM;
    int hb = cs.hasb ? 1 : 0;
    for (int tg = 0; tg < nrt * ntt; tg++) {
        std::barrier<> tb(MX_NT);
        std::barrier<> s0(32), s1(32), s2(32), s3(32), s4(32), s5(32), s6(32), s7(32);
        tgbar = &tb;
        sgbar[0] = &s0; sgbar[1] = &s1; sgbar[2] = &s2; sgbar[3] = &s3;
        sgbar[4] = &s4; sgbar[5] = &s5; sgbar[6] = &s6; sgbar[7] = &s7;
        std::vector<std::thread> th;
        for (int tid = 0; tid < MX_NT; tid++)
            th.emplace_back([&, tid] {
                my_sg = tid / 32;
                my_lane = tid % 32;
                // the GGUF formats' up product (MX_GLU) is a matrix of its own, buffer 1
                gemm_mx(w.data(), MX_FMT != 0 ? (const ushort *)(w.data() + w.size() / 2) : sc.data(), bi.data(), x.data(), bias.data(), out.data(),
#if MX_RES
                        res.data(),
#endif
                        cs.rows, cs.cols, cs.ntok, cs.group,
                        cs.sfmt, hb, cs.ostride, cs.obase, uint(tg), uint(tid), uint(tid / 32), uint(tid % 32));
            });
        for (auto &t : th) t.join();
    }
    if (dump) {
        FILE *f = fopen(dump, "wb");
        for (auto v : out) { float o = float(v); fwrite(&o, 4, 1, f); }
        fwrite(res.data(), 4, res.size(), f);
        fclose(f);
        return 0;
    }
    // the bound: weights rounded to half (2^-11 of each) and, unless MX_XF or MX_XH, the activations too
    double rel = (MX_XF || MX_XH) ? 1.0e-3 : 2.0e-3;
    int bad = 0;
    // the sum of matrix row `wr` for token t plus its bias (`bias[bb]`), and the sum of the terms' magnitudes
    auto dot = [&](int t, int wr, int bb, double &mag) {
        double s = cs.hasb ? double(bias[bb]) : 0.0;
        mag = std::fabs(s);
        for (int k = 0; k < cs.cols; k++) {
#if MX_FMT == 8
            const uchar *blk = w.data() + (size_t(wr) * (cs.cols / 32) + k / 32) * 34;
            ushort d;
            memcpy(&d, blk, 2);
            double wv = double(as_type<half>(d)) * double((signed char)blk[2 + k % 32]);
#elif MX_G
            double wv = block_weight(w.data() + (size_t(wr) * (cs.cols / MX_BLKN) + k / MX_BLKN) * MX_BLK, k % MX_BLKN);
#else
            uchar by = w[size_t(wr) * cs.cols / 2 + k / 2];
            int q = k % 2 ? by >> 4 : by & 15;
            size_t gi = size_t(wr) * g + k / cs.group;
            double wv = scv[gi] * q + biv[gi];
#endif
            double term = wv * double(x[size_t(t) * cs.cols + k]);
            s += term;
            mag += std::fabs(term);
        }
        return s;
    };
    for (int t = 0; t < cs.ntok; t++)
        for (int c = 0; c < cs.ostride; c++) {
            float got = float(out[size_t(t) * cs.ostride + c]);
            int r = c - cs.obase;
            if (r < 0 || r >= cs.rows) {
                if (!std::isnan(got)) bad++;
                continue;
            }
            double s, mag;
#if MX_GLU
            // silu(g) * u: an error of e in g moves it by at most 1.1 e |u|, one of e in u by |silu(g)| e <= |g| e
            double gm, um, gs = dot(t, r, r, gm), us = dot(t, cs.rows + r, cs.rows + r, um);
            s = gs / (1.0 + std::exp(-gs)) * us;
            mag = 1.1 * gm * std::fabs(us) + std::fabs(gs) * um + std::fabs(s);
#else
            s = dot(t, r, cs.obase + r, mag);
#endif
#if MX_RES
            double rv = res[size_t(t) * cs.ostride + c];
            s += rv;
            mag += std::fabs(rv);
#endif
            double err = std::fabs(double(got) - s) / (mag + 1e-9);
            if (!(err <= rel)) bad++;
            if (err > worst || std::isnan(err)) worst = std::isnan(err) ? INFINITY : err;
        }
    return bad;
}

int main() {
    std::mt19937 rng(1234);
    if (const char *dump = getenv("MX_DUMP")) {
        // 45 tokens, 256 columns in groups of 64, f16 scales, a bias; MX_DUMP_ROWS rows (the output's with MX_GLU)
        int rows = atoi(getenv("MX_DUMP_ROWS"));
        double worst = 0.0;
        run(Case{rows, 256, 64, 45, 0, rows, 0, true}, rng, worst, dump);
        return 0;
    }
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
        Case c = cs;
#if MX_G && MX_BLKN == 256
        c.cols = cs.cols < 200 ? 256 : 512;
#endif
        if (c.cols % MX_BK) continue;
        bad += run(c, rng, worst);
    }
    printf("gemm_mx BM %d BN %d BK %d hmma %d xf %d sgl %d db %d pf %d xh %d wm %d glu %d oh %d res %d order %d fmt %d cb %d nt %d: worst %.3e, %d bad\n",
           MX_BM, MX_BN, MX_BK, MX_HMMA, MX_XF, MX_SGL, MX_DB, MX_PF, MX_XH, MX_WM, MX_GLU, MX_OH, MX_RES, MF_ORDER, MX_FMT, MX_CB, MX_NT, worst, bad);
    return bad ? 1 : 0;
}
