// Runs the SIMD-group kernels of tests/msl/simd.msl (kksimp/ail#1651, std.gpu.6) through shim.h and compares each row
// with the definition: an `int` row is the wrapping sum (any order); a `float` row whose group's rows all take at least 16
// steps is lane `l` of `w` adding its steps l, l + w, ... in order (with -DCHUNK, its l-th contiguous block), then the tree of std.gpu.42 over the `w` lane sums;
// shorter rows add in order. Grids of every size, threadgroups of 32 to 256, exact and rounded-up grids.
#include "shim.h"
#include <cstdio>
#include <functional>
#include <random>
#include <thread>
#include <vector>
#include "kernels.h"

static int fails = 0;
// Every SIMD group of a dispatch over `grid` threads in threadgroups of `tg`, its lanes as threads.
static void launch(long grid, long tg, const std::function<void(uint)>& body, std::vector<int>& width) {
    width.assign(grid, 0);
    for (long t0 = 0; t0 < grid; t0 += tg)
        for (long s0 = t0; s0 < t0 + tg && s0 < grid; s0 += 32) {
            int w = (int)std::min(std::min(32L, grid - s0), t0 + tg - s0);
            std::barrier<> bar(w);
            Group g{w, &bar, {}};
            std::vector<std::thread> ts;
            for (int l = 0; l < w; l++) {
                width[s0 + l] = w;
                ts.emplace_back([&, l] { sg = &g; sg_lane = l; body(uint(s0 + l)); });
            }
            for (auto& t : ts) t.join();
        }
}
static float tree(std::vector<float> t) {
    size_t p = 4; while (p < t.size()) p <<= 1;
    t.resize(p, 0.0f);
    while (t.size() > 1) { std::vector<float> u; for (size_t i = 0; i < t.size(); i += 2) u.push_back(t[i] + t[i + 1]); t = u; }
    return t[0];
}
// A row of `trip` steps whose step `c` adds `term(c)`, summed as the kernel's group of `w` lanes must.
static float defined(long trip, int w, const std::function<float(long)>& term) {
    if (trip < 16) { float a = 0.0f; for (long c = 0; c < trip; c++) a += term(c); return a; }
    std::vector<float> part(w, 0.0f);
#ifdef CHUNK
    long cb = (trip + w - 1) / w;  // lane l: the l-th contiguous block of cb steps
    for (int l = 0; l < w; l++) for (long c = l * cb; c < trip && c < (l + 1) * cb; c++) part[l] += term(c);
#else
    for (int l = 0; l < w; l++) for (long c = l; c < trip; c += w) part[l] += term(c);
#endif
    return tree(part);
}
static float f16(ushort h) {
    int e = (h >> 10) & 31, m = h & 1023; float v;
    if (e == 0) v = std::ldexp((float)m, -24); else if (e == 31) v = m ? NAN : INFINITY; else v = std::ldexp((float)(m | 1024), e - 25);
    return (h & 0x8000) ? -v : v;
}
static float bf16(ushort h) { uint u = uint(h) << 16; float f; memcpy(&f, &u, 4); return f; }
static void same_f(const char* what, long n, long tg, bool up, long r, float got, float want) {
    if (memcmp(&got, &want, 4) != 0 && !(std::isnan(got) && std::isnan(want))) {
        if (fails < 20) printf("RED %s n=%ld tg=%ld up=%d row %ld: got %.9g want %.9g\n", what, n, tg, up, r, got, want);
        fails++;
    }
}

int main() {
    std::mt19937_64 rng(1651);
    std::uniform_real_distribution<float> uf(-1.0f, 1.0f);
    long ns[] = {1, 5, 31, 32, 33, 100, 257};
    long tgs[] = {32, 64, 96, 256};
    int runs = 0;
    for (long n : ns) for (long tg : tgs) for (int up = 0; up < 2; up++) {
        long grid = up ? (n + 31) / 32 * 32 : n;
        std::vector<int> width;
        // int rows: wrapping sums of 64-bit products.
        for (long cols : {8L, 37L, 300L}) {
            std::vector<long> w(n * cols), x(cols), out(grid, 0);
            for (auto& v : w) v = (long)rng(); for (auto& v : x) v = (long)rng();
            long mc = cols, nn = n;
            launch(grid, tg, [&](uint g) { k_main_irow0::main_irow0(out.data(), w.data(), x.data(), mc, nn, g); }, width);
            for (long r = 0; r < n; r++) {
                ulong s = 0; for (long c = 0; c < cols; c++) s += ulong(w[r * cols + c]) * ulong(x[c]);
                if ((ulong)out[r] != s) { if (fails < 20) printf("RED irow n=%ld cols=%ld row %ld\n", n, cols, r); fails++; }
            }
            runs++;
        }
        // float rows of groups, a counter advanced in the inner loop.
        for (long cols : {64L, 256L, 1600L}) {
            long group = 16, gpr = cols / group;
            std::vector<float> w(n * cols), x(cols), out(grid, 0.0f);
            for (auto& v : w) v = uf(rng); for (auto& v : x) v = uf(rng);
            long mc = cols, mg = group, nn = n;
            launch(grid, tg, [&](uint g) { k_main_frow1::main_frow1(out.data(), w.data(), x.data(), mc, mg, nn, g); }, width);
            for (long r = 0; r < n; r++) {
                float want = defined(gpr, width[r], [&](long g) {
                    float t = 0.0f; for (long k = 0; k < group; k++) t += w[r * cols + g * group + k] * x[g * group + k]; return t; });
                same_f("frow", n, tg, up, r, out[r], want);
            }
            runs++;
        }
        // half and bfloat16 weights from bytes.
        for (long cols : {8L, 100L, 1024L}) {
            std::vector<uchar> d(2 * n * cols);
            for (auto& v : d) v = (uchar)rng();
            for (size_t i = 1; i < d.size(); i += 2) d[i] &= 0xBB;  // no infinities or NaNs
            std::vector<float> x(cols), oh(grid, 0.0f), ob(grid, 0.0f);
            for (auto& v : x) v = uf(rng);
            long mc = cols, nn = n;
            launch(grid, tg, [&](uint g) { k_main_hrow3::main_hrow3(oh.data(), x.data(), d.data(), mc, nn, g); }, width);
            launch(grid, tg, [&](uint g) { k_main_brow4::main_brow4(ob.data(), x.data(), d.data(), mc, nn, g); }, width);
            for (long r = 0; r < n; r++) {
                auto h = [&](long c) { long at = 2 * (r * cols + c); return ushort(d[at] | (d[at + 1] << 8)); };
                same_f("hrow", n, tg, up, r, oh[r], defined(cols, width[r], [&](long c) { return f16(h(c)) * x[c]; }));
                same_f("brow", n, tg, up, r, ob[r], defined(cols, width[r], [&](long c) { return bf16(h(c)) * x[c]; }));
            }
            runs++;
        }
    }
    if (fails) { printf("SIMD CHECK RED: %d rows wrong\n", fails); return 1; }
    printf("SIMD CHECK GREEN (%d dispatches)\n", runs);
    return 0;
}
