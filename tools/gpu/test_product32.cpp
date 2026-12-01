// Runs the product kernel of msl/layer32.h (LAYER32_PRODUCT, std.gpu.21) as C++ with its threads and barriers, in every layout
// (alone, rounds, cooperative tree), and compares each row with the tree sum of its `fold32_term`s (std.gpu.42). The integer dots
// are scalar stand-ins for the Metal vector code; everything else is the kernel's own text. Exit status 1 on any difference.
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
#include "msl/layer.h"
#undef SF_THREAD
#include "msl/ops32.h"
struct int3 { int x, y, z; };
struct int2 { int x, y; };
static int dot1(const uint *wp, const uint *xt, uint gw) {
    int t = 0;
    for (uint i = 0; i < gw; i++)
        for (int b = 0; b < 4; b++) {
            uint w = wp[i] >> (8 * b);
            t += int(w & 15u) * int((signed char)(xt[i] >> (8 * b))) + int((w >> 4) & 15u) * int((signed char)(xt[gw + i] >> (8 * b)));
        }
    return t;
}
static int layer32_u4i8(const uint *wp, const uint *xt, uint gw) { return dot1(wp, xt, gw); }
static int3 layer32_u4i8x3(const uint *wp, const uint *xa, const uint *xb, const uint *xc, uint gw) {
    return int3{dot1(wp, xa, gw), dot1(wp, xb, gw), dot1(wp, xc, gw)};
}
static int2 layer32_u4i8_pair(const uint *wa, const uint *xa, const uint *wb, const uint *xb) {
    return int2{dot1(wa, xa, 8), dot1(wb, xb, 8)};
}
#include "msl/layer32.h"
LAYER32_PRODUCT(product_c512, 512)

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
static std::mt19937 rng(7);
static uint rnd() { return rng(); }
static ushort f16bits(float f) { _Float16 h = (_Float16)f; ushort u; memcpy(&u, &h, 2); return u; }

#ifndef GW
#define GW 4  // words of weights a group (the model's 64-column group is 8: the paired loads of layer32_u4i8_pair)
#endif
static int run(int groups, int tpr, int rpt, int rounds, int mode, int rows, int has_res) {
    const int gw = GW, gb = 4 * GW;
    int rb = groups * gb;
    std::vector<uchar> w(size_t(rows) * rb);
    for (auto &b : w) b = uchar(rnd());
    std::vector<uint> x0(groups * 2 * gw), x1(groups * 2 * gw), x2(groups * 2 * gw);
    for (auto *x : {&x0, &x1, &x2}) for (auto &v : *x) v = rnd();
    std::vector<ushort> sc(rows * groups), bi(rows * groups);
    for (auto &v : sc) v = f16bits(float(rnd() % 2000) / 997.0f - 1.0f);
    for (auto &v : bi) v = f16bits(float(rnd() % 2000) / 1999.0f - 0.5f);
    std::vector<float> sx(groups), cx(groups), xs(groups), res(rows), out(rows, -1.0f), want(rows);
    for (int g = 0; g < groups; g++) { sx[g] = float(rnd() % 1000) / 7001.0f; cx[g] = float(rnd() % 1000) / 333.0f - 1.5f; xs[g] = float(rnd() % 1000) / 77.0f - 6.0f; }
    for (auto &v : res) v = float(rnd() % 1000) / 13.0f;
    for (int r = 0; r < rows; r++) {
        std::vector<float> t;
        for (int g = 0; g < groups; g++) {
            const uint *wp = (const uint *)(w.data() + size_t(r) * rb + size_t(g) * gb);
            uint c0 = g * 2 * gw;
            int a0 = 0, a1 = 0, a2 = 0;
            if (mode == 0) { int3 a = layer32_u4i8x3(wp, x0.data() + c0, x1.data() + c0, x2.data() + c0, gw); a0 = a.x; a1 = a.y; a2 = a.z; }
            else a0 = layer32_u4i8(wp, x0.data() + c0, gw);
            t.push_back(fold32_term(mode, a0, a1, a2, e32_scale(sc[r * groups + g], 0), e32_scale(bi[r * groups + g], 0), sx[g], cx[g], xs[g]));
        }
        float s = tree(t);
        want[r] = has_res ? res[r] + s : s;
    }
    int lanes = 1, soff = 0, srow = groups, sgrp = 1, boff = 0, brow = groups, bgrp = 1, sfmt = 0, r0 = 0, xp = 0;
    uint tg = tpr * rpt;
    uint ngroups = (rows + rpt - 1) / rpt;
    for (uint g = 0; g < ngroups; g++) {
        b_total = tg; b_count = 0;
        std::vector<std::thread> ts;
        for (uint t = 0; t < tg; t++) ts.emplace_back([&, t, g] {
            product_c512(w.data(), x0.data(), x1.data(), x2.data(), sc.data(), bi.data(), sx.data(), cx.data(), xs.data(), out.data(), res.data(),
                groups, lanes, mode, soff, srow, sgrp, boff, brow, bgrp, sfmt, r0, rb, gb, tpr, rpt, rows, xp, has_res, rounds, t, g);
        });
        for (auto &t : ts) t.join();
    }
    int bad = 0;
    for (int r = 0; r < rows; r++) if (memcmp(&out[r], &want[r], 4) != 0) bad++;
    printf("groups %d tpr %d rpt %d rounds %d mode %d rows %d res %d: %d differ\n", groups, tpr, rpt, rounds, mode, rows, has_res, bad);
    return bad;
}
int main() {
    int bad = 0;
    // {groups, tpr, rpt, rounds}: rpt * groups <= 512 (the memory of this instance)
    int cases[][4] = {{200, 16, 2, 0}, {280, 16, 1, 0}, {100, 8, 4, 0}, {64, 4, 8, 0}, {32, 4, 8, 0}, {5, 4, 8, 0}, {4, 4, 8, 0}, {3, 4, 8, 0},
                      {50, 32, 1, 0}, {60, 32, 1, 0}, {150, 1, 32, 0}, {16, 1, 32, 0}, {70, 16, 2, 1}, {40, 4, 8, 1}, {300, 16, 1, 1}};
    for (auto &c : cases)
        for (int mode : {0, 1})
            for (int hr : {0, 1}) bad += run(c[0], c[1], c[2], c[3], mode, 37, hr);
    printf("%s\n", bad ? "FAIL" : "all match");
    return bad != 0;
}
