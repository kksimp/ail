// Runs the fused fold kernels of msl/fused32.h (std.gpu.37) as C++ and compares every output, bit for bit, with `fold_f32` of
// msl/ops32.h (std.gpu.25) applied to the integer sums of the same rows, which are computed here from the definitions of
// type.bytes.24 and type.bytes.25 (not from a kernel). Exit status 1 on any difference.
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
typedef unsigned long ulong;
typedef unsigned char uchar;
namespace precise { static float sqrt(float x) { return std::sqrt(x); } }
#define kernel
#define device
#define constant const
#define threadgroup static
#define threadgroup_barrier(x) shim_barrier()
namespace mem_flags { enum { mem_threadgroup, mem_device }; }
typedef _Float16 half;
template <class T, class U> static T as_type(U u) { T t; static_assert(sizeof(T) == sizeof(U), "size"); memcpy(&t, &u, sizeof t); return t; }
static std::mutex bm; static std::condition_variable bc; static int b_count = 0, b_total = 1, b_gen = 0;
static void shim_barrier() {
    std::unique_lock<std::mutex> l(bm);
    int g = b_gen;
    if (++b_count == b_total) { b_count = 0; b_gen++; bc.notify_all(); }
    else bc.wait(l, [&] { return g != b_gen; });
}
// The few Metal vector types the fused kernels use; short4 wraps at 16 bits as the GPU's does.
struct uchar4 { unsigned char x, y, z, w; };
struct char4 { signed char x, y, z, w; };
struct short4 {
    short x, y, z, w;
    short4() : x(0), y(0), z(0), w(0) {}
    explicit short4(int v) : x((short)v), y((short)v), z((short)v), w((short)v) {}
    explicit short4(uchar4 v) : x(v.x), y(v.y), z(v.z), w(v.w) {}
    explicit short4(char4 v) : x(v.x), y(v.y), z(v.z), w(v.w) {}
};
static short4 sk(int a, int b, int c, int d) { short4 r; r.x = (short)a; r.y = (short)b; r.z = (short)c; r.w = (short)d; return r; }
static short4 operator*(short4 a, short4 b) { return sk(a.x * b.x, a.y * b.y, a.z * b.z, a.w * b.w); }
static short4 operator+(short4 a, short4 b) { return sk(a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w); }
static short4 operator-(short4 a, short4 b) { return sk(a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w); }
static short4 &operator+=(short4 &a, short4 b) { a = a + b; return a; }
struct float4 {
    float x, y, z, w;
    float4() : x(0), y(0), z(0), w(0) {}
    explicit float4(float v) : x(v), y(v), z(v), w(v) {}
    explicit float4(char4 v) : x(v.x), y(v.y), z(v.z), w(v.w) {}
};
// The products and sums are exact integers in float (the kernel's premise), so a * b + c is what a fused multiply-add gives.
static float4 fma(float4 a, float4 b, float4 c) { float4 r; r.x = a.x * b.x + c.x; r.y = a.y * b.y + c.y; r.z = a.z * b.z + c.z; r.w = a.w * b.w + c.w; return r; }
#pragma GCC diagnostic ignored "-Wattributes"
#include "msl/ops32.h"
#define thread
#ifndef FQ_R
#define FQ_R 1
#endif
#ifndef FQ_NO
#define FQ_NO 32
#endif
#include "msl/fused32.h"
#include "msl/fused32k.h"
#undef thread
typedef std::function<void(uint, uint, uint)> K;
static void dispatch(uint total, uint tg, K k) {
    for (uint g = 0; g * tg < total; g++) {
        b_total = tg; b_count = 0;
        std::vector<std::thread> ts;
        for (uint t = 0; t < tg; t++) ts.emplace_back([&, t, g] { k(g * tg + t, t, g); });
        for (auto &t : ts) t.join();
    }
}
static std::mt19937_64 rng(11);
static unsigned char rb8() { return (unsigned char)(rng() >> 20); }
static float rnd(float s) { return ((float)(rng() % 2000001) / 1000000.0f - 1.0f) * s; }
static int i8(unsigned char v) { return v < 128 ? v : v - 256; }
static long fails = 0, checks = 0;
static ushort half_bits(float x) { _Float16 h = (_Float16)x; ushort b; memcpy(&b, &h, 2); return b; }
static ushort bf16_bits(float x) { uint u; memcpy(&u, &x, 4); return (ushort)(u >> 16); }
// `acts[t]`: k columns of lane t; the block_i8 layout with `lanes` lanes.
static std::vector<unsigned char> block_i8(const std::vector<unsigned char> &acts, int lanes, int k) {
    std::vector<unsigned char> xt(k * lanes, 0);
    for (int t = 0; t < lanes; t++) for (int c = 0; c < k; c++) xt[(c / 4 * lanes + t) * 4 + c % 4] = acts[t * k + c];
    return xt;
}
static int sc_of(const unsigned char *b, int j, int which) {
    const unsigned char *s = b + 4;
    if (j < 4) return s[j + 4 * which] & 63;
    if (which == 0) return (s[j + 4] & 15) | ((s[j - 4] >> 6) << 4);
    return (s[j + 4] >> 4) | ((s[j] >> 6) << 4);
}
enum { U4I8, Q40, Q80, Q4K };
static void run(int fmt, int mode, int rows, int groups, int lanes, int sfmt, int r0) {
    const int planes = (mode == 0 || mode == 2) ? 3 : 1;
    int gb = 16, rbytes = groups * gb;                       // u4i8: 16 bytes a group, 32 columns
    int cols = fmt == U4I8 ? groups * 2 * gb : fmt == Q4K ? groups * 256 : groups * 32;
    int bsz = fmt == Q40 ? 18 : fmt == Q80 ? 34 : 144;
    size_t wbytes = fmt == U4I8 ? (size_t)(rows + r0) * rbytes : (size_t)(rows + r0) * groups * bsz;
    std::vector<unsigned char> w(wbytes);
    for (auto &v : w) v = rb8();
    // scales and biases: for the GGUF formats they are the first halves of a block, in the weight buffer itself
    std::vector<ushort> scb, bib;
    int soff, srow, sgrp, boff, brow, bgrp;
    auto putscale = [&](float x) { return sfmt == 1 ? bf16_bits(x) : half_bits(x); };
    if (fmt == U4I8) {
        scb.resize(rows * groups); bib.resize(rows * groups);
        for (auto &v : scb) v = putscale(rnd(0.5f));
        for (auto &v : bib) v = putscale(rnd(0.5f));
        soff = 0; srow = groups; sgrp = 1; boff = 0; brow = groups; bgrp = 1;
    } else {
        int hp = bsz / 2;
        for (int r = 0; r < rows + r0; r++) for (int g = 0; g < groups; g++) {
            unsigned char *b = w.data() + ((size_t)r * groups + g) * bsz;
            ushort d = half_bits(rnd(0.5f)), dm = half_bits(rnd(0.5f));
            if (sfmt == 1) { d = bf16_bits(rnd(0.5f)); dm = bf16_bits(rnd(0.5f)); }
            memcpy(b, &d, 2); if (fmt == Q4K) memcpy(b + 2, &dm, 2);
        }
        soff = r0 * groups * hp; srow = groups * hp; sgrp = hp; boff = soff + 1; brow = srow; bgrp = hp;
    }
    // activations: `planes` buffers of `lanes` lanes
    std::vector<std::vector<unsigned char>> xt(3), acts(3);
    for (int p = 0; p < 3; p++) {
        acts[p].resize(lanes * cols);
        for (auto &v : acts[p]) v = (p == 1 && lanes == 4) ? ((rb8() & 1) ? 0x80 : 0x7f) : rb8();
        xt[p] = block_i8(acts[p], lanes, cols);
    }
    int outs = groups * rows;
    std::vector<float> sx(lanes * groups), cx(lanes * groups), xs(lanes * groups);
    for (auto &v : sx) v = rnd(0.01f);
    for (auto &v : cx) v = rnd(3.f);
    for (auto &v : xs) v = rnd(40.f);
    // reference integer sums, the fold_f32 layout: sums[(row * groups + g) * lanes + lane], plane p at p * pstride
    int pstride = rows * groups * lanes;
    std::vector<int> sums(pstride * 3, 0);
    for (int row = 0; row < rows; row++) for (int g = 0; g < groups; g++) for (int lane = 0; lane < lanes; lane++) for (int p = 0; p < (fmt == Q4K ? 2 : planes); p++) {
        const std::vector<unsigned char> &x = acts[fmt == Q4K ? 0 : p];
        const unsigned char *xl = x.data() + (size_t)lane * cols;
        long s0 = 0, s1 = 0;
        if (fmt == U4I8) {
            const unsigned char *wp = w.data() + (size_t)(row + r0) * rbytes + (size_t)g * gb;
            for (int k = 0; k < gb; k++) s0 += (long)(wp[k] & 15) * i8(xl[g * 2 * gb + k]) + (long)(wp[k] >> 4) * i8(xl[g * 2 * gb + gb + k]);
        } else {
            const unsigned char *blk = w.data() + ((size_t)(row + r0) * groups + g) * bsz;
            int c0 = g * (fmt == Q4K ? 256 : 32);
            for (int c = 0; c < (fmt == Q4K ? 256 : 32); c++) {
                int xv = i8(xl[c0 + c]);
                if (fmt == Q40) { int v = c < 16 ? blk[2 + c] & 15 : blk[2 + c - 16] >> 4; s0 += (long)(v - 8) * xv; }
                if (fmt == Q80) s0 += (long)i8(blk[2 + c]) * xv;
                if (fmt == Q4K) { int j = c / 32, ch = j / 2; int v = (j & 1) ? blk[16 + 32 * ch + c % 32] >> 4 : blk[16 + 32 * ch + c % 32] & 15;
                    s0 += (long)sc_of(blk, j, 0) * v * xv; s1 += (long)sc_of(blk, j, 1) * xv; }
            }
        }
        sums[(size_t)p * pstride + (row * groups + g) * lanes + lane] = (int)(fmt == Q4K && p == 1 ? s1 : s0);
    }
    const ushort *scp = fmt == U4I8 ? scb.data() : (const ushort *)w.data();
    const ushort *bip = fmt == U4I8 ? bib.data() : (const ushort *)w.data();
    std::vector<float> want(outs * lanes / groups * 1 * 1 + 0), got;
    want.assign(rows * lanes, 0.f); got.assign(rows * lanes, -1.f);
    dispatch(rows * lanes * 32, 32, [&](uint i, uint l, uint g) {
        fold_f32(sums.data(), scp, bip, sx.data(), cx.data(), xs.data(), want.data(), groups, lanes, mode, pstride, soff, srow, sgrp, boff, brow, bgrp, lanes, sfmt, i, l, g);
    });
    const uint *xp0 = (const uint *)xt[0].data(), *xp1 = (const uint *)xt[1].data(), *xp2 = (const uint *)xt[2].data();
    dispatch(rows / FQ_R * 32, 32, [&](uint i, uint l, uint g) {
        const unsigned char *wb = w.data();
        if (fmt == U4I8) fold_u4i8(wb, xp0, xp1, xp2, scp, bip, sx.data(), cx.data(), xs.data(), got.data(), groups, lanes, mode, soff, srow, sgrp, boff, brow, bgrp, sfmt, r0, rbytes, gb, l, g);
        if (fmt == Q40) fold_q4_0(wb, xp0, xp1, xp2, scp, bip, sx.data(), cx.data(), xs.data(), got.data(), groups, lanes, mode, soff, srow, sgrp, boff, brow, bgrp, sfmt, r0, l, g);
        if (fmt == Q80) fold_q8_0(wb, xp0, xp1, xp2, scp, bip, sx.data(), cx.data(), xs.data(), got.data(), groups, lanes, mode, soff, srow, sgrp, boff, brow, bgrp, sfmt, r0, l, g);
        if (fmt == Q4K) fold_q4_k(wb, xp0, xp1, xp2, scp, bip, sx.data(), cx.data(), xs.data(), got.data(), groups, lanes, mode, soff, srow, sgrp, boff, brow, bgrp, sfmt, r0, l, g);
    });
    for (int j = 0; j < rows * lanes; j++) {
        checks++;
        uint a, b; memcpy(&a, &got[j], 4); memcpy(&b, &want[j], 4);
        if (a != b && !(got[j] != got[j] && want[j] != want[j])) { if (fails++ < 20) printf("FAIL fmt %d mode %d rows %d groups %d lanes %d sfmt %d [%d]: got %.9g want %.9g\n", fmt, mode, rows, groups, lanes, sfmt, j, got[j], want[j]); }
    }
}
// The 256 weights of a K-format block as ggml's dequantize_row_* loops decode them, scales not applied (type.bytes.34 and .35).
enum { K6 = 4, K5, K3, K2 };
static void kweights(int fmt, const unsigned char *b, int *y) {
    if (fmt == K6) for (int n = 0; n < 2; n++) { const unsigned char *ql = b + 64 * n, *qh = b + 128 + 32 * n;
        for (int l = 0; l < 32; l++) {
            y[128 * n + l] = ((ql[l] & 15) | (((qh[l] >> 0) & 3) << 4)) - 32;
            y[128 * n + l + 32] = ((ql[l + 32] & 15) | (((qh[l] >> 2) & 3) << 4)) - 32;
            y[128 * n + l + 64] = ((ql[l] >> 4) | (((qh[l] >> 4) & 3) << 4)) - 32;
            y[128 * n + l + 96] = ((ql[l + 32] >> 4) | (((qh[l] >> 6) & 3) << 4)) - 32; } }
    if (fmt == K5) { int u1 = 1, u2 = 2; for (int jj = 0; jj < 4; jj++) { const unsigned char *ql = b + 48 + 32 * jj;
        for (int l = 0; l < 32; l++) { y[64 * jj + l] = (ql[l] & 15) + ((b[16 + l] & u1) ? 16 : 0); y[64 * jj + 32 + l] = (ql[l] >> 4) + ((b[16 + l] & u2) ? 16 : 0); }
        u1 <<= 2; u2 <<= 2; } }
    if (fmt == K3) { int m = 1, o = 0; for (int n = 0; n < 2; n++) { const unsigned char *q = b + 32 + 32 * n; int shift = 0;
        for (int j = 0; j < 4; j++) { for (int half = 0; half < 2; half++) for (int l = 0; l < 16; l++)
            y[o + 16 * half + l] = ((q[16 * half + l] >> shift) & 3) - ((b[16 * half + l] & m) ? 0 : 4);
            o += 32; shift += 2; m <<= 1; } } }
    if (fmt == K2) { int o = 0; for (int n = 0; n < 2; n++) { const unsigned char *q = b + 16 + 32 * n; int shift = 0;
        for (int j = 0; j < 4; j++) { for (int half = 0; half < 2; half++) for (int l = 0; l < 16; l++) y[o + 16 * half + l] = (q[16 * half + l] >> shift) & 3;
            o += 32; shift += 2; } } }
}
// ggml's unpacking of the 16 signed scales of a Q3_K block (the aux / kmask words of dequantize_row_q3_K).
static void q3_scales(const unsigned char *b, int *out) {
    unsigned int aux[4], tmp;
    memcpy(aux, b + 96, 12); aux[3] = 0;
    tmp = aux[2];
    aux[2] = ((aux[0] >> 4) & 0x0f0f0f0fu) | (((tmp >> 4) & 0x03030303u) << 4);
    aux[3] = ((aux[1] >> 4) & 0x0f0f0f0fu) | (((tmp >> 6) & 0x03030303u) << 4);
    aux[0] = (aux[0] & 0x0f0f0f0fu) | (((tmp >> 0) & 0x03030303u) << 4);
    aux[1] = (aux[1] & 0x0f0f0f0fu) | (((tmp >> 2) & 0x03030303u) << 4);
    const signed char *s = (const signed char *)aux;
    for (int g = 0; g < 16; g++) out[g] = s[g] - 32;
}
// The K formats: the sums are the scale-weighted `sumi` and `summs` of mode 4 (Q6_K and Q3_K: `sumi` only), folded by `fold_f32`.
static void runk(int fmt, int rows, int groups, int lanes, int sfmt, int r0) {
    int bsz = fmt == K6 ? 210 : fmt == K5 ? 176 : fmt == K3 ? 110 : 84, hp = bsz / 2, cols = groups * 256;
    int doff = fmt == K6 ? 208 : fmt == K5 ? 0 : fmt == K3 ? 108 : 80;       // byte offset of `d`; Q5_K and Q2_K have `dmin` 2 bytes on
    bool hasmin = fmt == K5 || fmt == K2;
    std::vector<unsigned char> w((size_t)(rows + r0) * groups * bsz);
    for (auto &v : w) v = rb8();
    auto putscale = [&](float x) { return sfmt == 1 ? bf16_bits(x) : half_bits(x); };
    for (int r = 0; r < rows + r0; r++) for (int g = 0; g < groups; g++) {
        unsigned char *b = w.data() + ((size_t)r * groups + g) * bsz;
        ushort d = putscale(rnd(0.5f)), dm = putscale(rnd(0.5f));
        memcpy(b + doff, &d, 2); if (hasmin) memcpy(b + doff + 2, &dm, 2);
    }
    int soff = r0 * groups * hp + doff / 2, srow = groups * hp, sgrp = hp, boff = soff + (hasmin ? 1 : 0), brow = srow, bgrp = hp;
    std::vector<unsigned char> acts(lanes * cols);
    for (auto &v : acts) v = (lanes == 4) ? ((rb8() & 1) ? 0x80 : 0x7f) : rb8();
    std::vector<unsigned char> xt = block_i8(acts, lanes, cols);
    std::vector<float> sx(lanes * groups), cx(lanes * groups), xs(lanes * groups);
    for (auto &v : sx) v = rnd(0.01f);
    for (auto &v : cx) v = rnd(3.f);
    for (auto &v : xs) v = rnd(40.f);
    int pstride = rows * groups * lanes;
    std::vector<int> sums(pstride * 3, 0);
    for (int row = 0; row < rows; row++) for (int g = 0; g < groups; g++) for (int lane = 0; lane < lanes; lane++) {
        const unsigned char *blk = w.data() + ((size_t)(row + r0) * groups + g) * bsz;
        const unsigned char *x = acts.data() + (size_t)lane * cols + g * 256;
        int y[256]; kweights(fmt, blk, y);
        int q3s[16]; if (fmt == K3) q3_scales(blk, q3s);
        long a0 = 0, a1 = 0;
        int gl = fmt == K5 ? 32 : 16, ng = 256 / gl;
        for (int j = 0; j < ng; j++) {
            long dot = 0, xsum = 0;
            for (int t = 0; t < gl; t++) { dot += (long)y[gl * j + t] * i8(x[gl * j + t]); xsum += i8(x[gl * j + t]); }
            long sc = fmt == K6 ? (signed char)blk[192 + j] : fmt == K3 ? q3s[j] : fmt == K5 ? sc_of(blk, j, 0) : (blk[j] & 15);
            a0 += sc * dot;
            if (fmt == K5) a1 += (long)sc_of(blk, j, 1) * xsum;
            if (fmt == K2) a1 += (long)(blk[j] >> 4) * xsum;
        }
        sums[(row * groups + g) * lanes + lane] = (int)a0;
        sums[pstride + (row * groups + g) * lanes + lane] = (int)a1;
    }
    const ushort *wp16 = (const ushort *)w.data();
    std::vector<float> want(rows * lanes, 0.f), got(rows * lanes, -1.f);
    dispatch(rows * lanes * 32, 32, [&](uint i, uint l, uint g) {
        fold_f32(sums.data(), wp16, wp16, sx.data(), cx.data(), xs.data(), want.data(), groups, lanes, 4, pstride, soff, srow, sgrp, boff, brow, bgrp, lanes, sfmt, i, l, g);
    });
    const uint *xp = (const uint *)xt.data();
    dispatch(rows * 32, 32, [&](uint i, uint l, uint g) {
        const unsigned char *wb = w.data();
        if (fmt == K6) fold_q6_k(wb, xp, xp, xp, wp16, wp16, sx.data(), cx.data(), xs.data(), got.data(), groups, lanes, 4, soff, srow, sgrp, boff, brow, bgrp, sfmt, r0, l, g);
        if (fmt == K5) fold_q5_k(wb, xp, xp, xp, wp16, wp16, sx.data(), cx.data(), xs.data(), got.data(), groups, lanes, 4, soff, srow, sgrp, boff, brow, bgrp, sfmt, r0, l, g);
        if (fmt == K3) fold_q3_k(wb, xp, xp, xp, wp16, wp16, sx.data(), cx.data(), xs.data(), got.data(), groups, lanes, 4, soff, srow, sgrp, boff, brow, bgrp, sfmt, r0, l, g);
        if (fmt == K2) fold_q2_k(wb, xp, xp, xp, wp16, wp16, sx.data(), cx.data(), xs.data(), got.data(), groups, lanes, 4, soff, srow, sgrp, boff, brow, bgrp, sfmt, r0, l, g);
    });
    for (int j = 0; j < rows * lanes; j++) {
        checks++;
        uint a, b; memcpy(&a, &got[j], 4); memcpy(&b, &want[j], 4);
        if (a != b && !(got[j] != got[j] && want[j] != want[j])) { if (fails++ < 20) printf("FAIL K fmt %d rows %d groups %d lanes %d sfmt %d [%d]: got %.9g want %.9g\n", fmt, rows, groups, lanes, sfmt, j, got[j], want[j]); }
    }
}
int main() {
    for (int sfmt = 0; sfmt < 2; sfmt++) for (int lanes : {1, 4, 8, 16}) for (int groups : {3, 33, 48}) {
        if (FQ_R * lanes > FQ_NO) continue;
        int rows = lanes == 1 ? 8 : 4;
        for (int mode : {0, 1}) run(U4I8, mode, rows, groups, lanes, sfmt, 1);
        for (int mode : {2, 3}) { run(Q40, mode, rows, groups, lanes, sfmt, 2); run(Q80, mode, rows, groups, lanes, sfmt, 0); }
        run(Q4K, 4, rows, groups, lanes, sfmt, 1);
        for (int kf = K6; kf <= K2; kf++) runk(kf, rows, groups, lanes, sfmt, 1);
    }
    printf("FQ_R %d FQ_NO %d: %ld outputs checked, %ld differ\n", FQ_R, FQ_NO, checks, fails);
    return fails != 0;
}
