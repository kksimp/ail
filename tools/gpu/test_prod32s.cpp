// Runs the SIMD-group product of msl/prod32s.h (PROD32S, std.gpu.21) as C++: 32 threads a SIMD group, the shuffles through
// shared memory and a barrier, and compares each row with the tree sum of its `fold32_term`s (std.gpu.42) and with
// LAYER32_PRODUCT's bits. The 16-byte integer dot is a scalar stand-in for the Metal vector code; everything else is the
// kernel's own text. Exit status 1 on any difference. Built and run by tools/gpu/test_msl.sh.
#include <cstdio>
#include <cstring>
#include <cmath>
#include <random>
#include <vector>
#include <thread>
#include <mutex>
#include <condition_variable>
typedef unsigned int uint;
typedef unsigned short ushort;
typedef unsigned char uchar;
typedef unsigned long ulong;
#define kernel
#define device
#define constant const
#define threadgroup static
#define threadgroup_barrier(x) shim_barrier()
namespace mem_flags { enum { mem_threadgroup, mem_device }; }
typedef _Float16 half;
template <class T, class U> static T as_type(U u) { T t; static_assert(sizeof(T) == sizeof(U), "size"); memcpy(&t, &u, sizeof t); return t; }
namespace precise { static float sqrt(float x) { return std::sqrt(x); } }
static std::mutex bm; static std::condition_variable bc; static int b_count = 0, b_total = 32, b_gen = 0;
static void shim_barrier() {
    std::unique_lock<std::mutex> l(bm);
    int g = b_gen;
    if (++b_count == b_total) { b_count = 0; b_gen++; bc.notify_all(); }
    else bc.wait(l, [&] { return g != b_gen; });
}
#pragma GCC diagnostic ignored "-Wattributes"
#include "msl/fold32.h"
struct uint4 {
    uint v[4];
    uint4() : v{0, 0, 0, 0} {}
    explicit uint4(uint a) : v{a, a, a, a} {}
    uint operator[](int i) const { return v[i]; }
    uint4 &operator^=(const uint4 &o) { for (int i = 0; i < 4; i++) v[i] ^= o.v[i]; return *this; }
};
static float shim_sh[32];
static int shim_ish[32];
static int shim_down(int v, int h, uint lane) {
    shim_ish[lane] = v;
    shim_barrier();
    int r = int(lane) + h < 32 ? shim_ish[lane + h] : v;
    shim_barrier();
    return r;
}
static float shim_down(float v, int h, uint lane) {
    shim_sh[lane] = v;
    shim_barrier();
    float r = int(lane) + h < 32 ? shim_sh[lane + h] : v;
    shim_barrier();
    return r;
}
static float shim_lane(float v, int k, uint lane) {
    shim_sh[lane] = v;
    shim_barrier();
    float r = shim_sh[k];
    shim_barrier();
    return r;
}
#define P32S_DOWN(v, h) shim_down(v, h, lane)
#define P32S_LANE(v, k) shim_lane(v, k, lane)
#define P32S_SG_ARGS uint lane, uint sgi, uint nsg, uint gid
static void p32s_load(uint *d, const uint *p, int n) { for (int q = 0; q < n; q++) d[q] = p[q]; }
static int p32s_dot(const uint *wv, const uint *lo, const uint *hi, int n, int) {
    int t = 0;
    for (int c = 0; c < n; c++)
        for (int b = 0; b < 4; b++) {
            uint w = wv[c] >> (8 * b);
            t += int(w & 15u) * int((signed char)(lo[c] >> (8 * b))) + int((w >> 4) & 15u) * int((signed char)(hi[c] >> (8 * b)));
        }
    return t;
}
#define thread
#include "msl/prod32s.h"
#undef thread
PROD32S(prod_r1_w4_s1, 1, 4, 1, 0)
PROD32S(prod_r2_w4_s2, 2, 4, 2, 0)
PROD32S(prod_r1_w8_s4, 1, 8, 4, 0)
PROD32S(prod_r2_w8_s1, 2, 8, 1, 0)
PROD32S(prod_r1_w8_s2, 1, 8, 2, 0)
PROD32S(prod_r1_w4_s4, 1, 4, 4, 0)

static float tree(std::vector<float> t) {
    size_t p = 4;
    while (p < t.size()) p *= 2;
    t.resize(p, 0.0f);
    for (; t.size() > 1; ) {
        std::vector<float> u;
        for (size_t i = 0; i < t.size(); i += 2) u.push_back(t[i] + t[i + 1]);
        t = u;
    }
    return t[0];
}
static std::mt19937 rng(11);
static uint rnd() { return rng(); }
static ushort f16bits(float f) { _Float16 h = (_Float16)f; ushort u; memcpy(&u, &h, 2); return u; }
static int dot_ref(const uint *wp, const uint *xt, int gw) {
    int t = 0;
    for (int i = 0; i < gw; i++)
        for (int b = 0; b < 4; b++) {
            uint w = wp[i] >> (8 * b);
            t += int(w & 15u) * int((signed char)(xt[i] >> (8 * b))) + int((w >> 4) & 15u) * int((signed char)(xt[gw + i] >> (8 * b)));
        }
    return t;
}
typedef void (*Kern)(const uchar *, const uint *, const uint *, const uint *, const ushort *, const ushort *, const float *,
                     const float *, const float *, float *, const float *, const int &, const int &, const int &, const int &,
                     const int &, const int &, const int &, const int &, const int &, const int &, const int &, const int &,
                     const int &, const int &, uint, uint, uint, uint);

static int run(Kern k, int R, int gw, int groups, int mode, int rows, int has_res, int sfmt) {
    int gb = gw * 4;
    int rb = groups * gb + 16;  // a padded row, as a model's may be
    int r0 = 1;                 // the rows start one row in
    std::vector<uchar> w(size_t(rows + r0) * rb);
    for (auto &b : w) b = uchar(rnd());
    std::vector<uint> x0(groups * 2 * gw), x1(groups * 2 * gw), x2(groups * 2 * gw);
    for (auto *xv : {&x0, &x1, &x2}) for (auto &v : *xv) v = rnd();
    int soff = 3, srow = groups + 1, sgrp = 1, boff = 5, brow = groups + 2, bgrp = 1;
    std::vector<ushort> sc(soff + rows * srow), bi(boff + rows * brow);
    for (auto &v : sc) v = sfmt == 1 ? ushort(as_type<uint>(float(rnd() % 2000) / 997.0f - 1.0f) >> 16) : f16bits(float(rnd() % 2000) / 997.0f - 1.0f);
    for (auto &v : bi) v = sfmt == 1 ? ushort(as_type<uint>(float(rnd() % 2000) / 1999.0f - 0.5f) >> 16) : f16bits(float(rnd() % 2000) / 1999.0f - 0.5f);
    std::vector<float> sx(groups), cx(groups), xs(groups), res(rows), out(rows, -1.0f), want(rows);
    for (int g = 0; g < groups; g++) { sx[g] = float(rnd() % 1000) / 7001.0f; cx[g] = float(rnd() % 1000) / 333.0f - 1.5f; xs[g] = float(rnd() % 1000) / 77.0f - 6.0f; }
    for (auto &v : res) v = float(rnd() % 1000) / 13.0f;
    for (int r = 0; r < rows; r++) {
        std::vector<float> t;
        for (int g = 0; g < groups; g++) {
            const uint *wp = (const uint *)(w.data() + size_t(r + r0) * rb + size_t(g) * gb);
            uint c0 = g * 2 * gw;
            int a0 = dot_ref(wp, x0.data() + c0, gw), a1 = 0, a2 = 0;
            if (mode == 0) { a1 = dot_ref(wp, x1.data() + c0, gw); a2 = dot_ref(wp, x2.data() + c0, gw); }
            t.push_back(fold32_term(mode, a0, a1, a2, e32_scale(sc[soff + r * srow + g * sgrp], sfmt), e32_scale(bi[boff + r * brow + g * bgrp], sfmt), sx[g], cx[g], xs[g]));
        }
        float s = tree(t);
        want[r] = has_res ? res[r] + s : s;
    }
    int xp = 0;
    uint nsg = 1;
    uint ngroups = (rows + R - 1) / R;
    for (uint g = 0; g < ngroups; g++) {
        b_total = 32; b_count = 0;
        std::vector<std::thread> ts;
        for (uint t = 0; t < 32; t++) ts.emplace_back([&, t, g] {
            k(w.data(), x0.data(), x1.data(), x2.data(), sc.data(), bi.data(), sx.data(), cx.data(), xs.data(), out.data(), res.data(),
              groups, mode, soff, srow, sgrp, boff, brow, bgrp, sfmt, r0, rb, rows, has_res, xp, t, 0, nsg, g);
        });
        for (auto &t : ts) t.join();
    }
    int bad = 0;
    for (int r = 0; r < rows; r++) if (memcmp(&out[r], &want[r], 4) != 0) bad++;
    printf("R %d gw %d groups %3d mode %d rows %d res %d sfmt %d: %d differ\n", R, gw, groups, mode, rows, has_res, sfmt, bad);
    return bad;
}
int main() {
    int bad = 0;
    // Rows of 1 to 4 groups (the padded tree of 4), up to 32 (one round), over 32 (rounds, and their own tree), the 140 of
    // the model's down product and the 512 at the limit; rows not a multiple of R.
    int gs[] = {1, 3, 4, 5, 8, 24, 31, 32, 33, 64, 100, 140, 300, 512};
    for (int groups : gs)
        for (int mode : {0, 1}) {
            int hr = groups % 2, sf = (groups / 3) % 2;
            bad += run(prod_r1_w4_s1, 1, 4, groups, mode, 5, hr, sf);
            bad += run(prod_r2_w4_s2, 2, 4, groups, mode, 7, 1 - hr, sf);
            bad += run(prod_r2_w8_s1, 2, 8, groups, mode, 3, 1 - hr, 1 - sf);
            bad += run(prod_r1_w8_s2, 1, 8, groups, mode, 4, hr, 1 - sf);
            if (groups <= 256) {  // the limit of 4 lanes a group
                bad += run(prod_r1_w8_s4, 1, 8, groups, mode, 9, hr, 1 - sf);
                bad += run(prod_r1_w4_s4, 1, 4, groups, mode, 6, 1 - hr, sf);
            }
        }
    printf("%s\n", bad ? "FAIL" : "all match");
    return bad != 0;
}
