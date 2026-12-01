// Runs a plan written by `layer.ail dump` with the kernels of tools/gpu/msl compiled as C++ (a stand-in for a Metal
// dispatch: one OS thread a thread of a threadgroup, groups one after the other) and compares every expected buffer
// (ADR 1353). It checks the plan itself in the cloud: buffer layouts, constants, thread counts and the order of the
// dispatches. `block_u4i8` (std.gpu.9) is an AIL string, so its sum is written out here.
// Usage: replay FILE.plan...; exit status 1 on any difference.
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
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
static std::mutex bm;
static std::condition_variable bc;
static int b_count = 0, b_total = 1, b_gen = 0;
static void shim_barrier() {
    std::unique_lock<std::mutex> l(bm);
    int g = b_gen;
    if (++b_count == b_total) { b_count = 0; b_gen++; bc.notify_all(); }
    else bc.wait(l, [&] { return g != b_gen; });
}
#pragma GCC diagnostic ignored "-Wattributes"
#include "../msl/sf64.h"
#include "../msl/ops.h"
#include "../msl/layer.h"
// The f32 profile (ADR 1369): compiled with -ffp-contract=off, so every operation is one f32 operation.
#include <cmath>
typedef _Float16 half;
template <class T, class U> static T as_type(U u) { T t; static_assert(sizeof(T) == sizeof(U), "size"); memcpy(&t, &u, sizeof t); return t; }
namespace precise { static float sqrt(float x) { return std::sqrt(x); } }
#undef SF_THREAD
#include "../msl/ops32.h"
#include "../msl/layer32.h"
#include "../msl/prefill32.h"

typedef std::function<void(uint, uint, uint)> K;
static void dispatch(uint total, uint tg, K k) {
    if (tg <= 1) { for (uint i = 0; i < total; i++) k(i, 0, i); return; }
    for (uint g = 0; g * tg < total; g++) {
        b_total = tg; b_count = 0;
        std::vector<std::thread> ts;
        for (uint t = 0; t < tg; t++) ts.emplace_back([&, t, g] { k(g * tg + t, t, g); });
        for (auto &t : ts) t.join();
    }
}

struct Reader {
    std::vector<uchar> d; size_t at = 0;
    uint u32() { uint v; memcpy(&v, &d[at], 4); at += 4; return v; }
    std::string str() { uint n = u32(); std::string s((char *)&d[at], n); at += n; return s; }
    std::vector<uchar> blob() { uint n = u32(); std::vector<uchar> b(d.begin() + at, d.begin() + at + n); at += n; return b; }
};
struct Buf { std::string name; std::vector<uchar> mem; };

// The sum of `bytes.dot_u4i8` for thread i = (row, group, lane), as the kernel of std.gpu.9.
static void u4i8(const uchar *w, const signed char *xt, int *out, int rb, int g, int r0, int groups, int tw, uint i) {
    uint lane = i % tw, gi = i / tw, group = gi % groups;
    size_t row = gi / groups + r0;
    const uchar *wp = w + row * rb + (size_t)group * g;
    uint c0 = group * 2 * g, c1 = c0 + g;
    int acc = 0;
    for (int k = 0; k < g; k++) {
        uint a = c0 + k, b = c1 + k;
        acc += (wp[k] & 15) * xt[(a / 4 * tw + lane) * 4 + a % 4] + (wp[k] >> 4) * xt[(b / 4 * tw + lane) * 4 + b % 4];
    }
    out[i] = acc;
}

// The fused product of tools/gpu/msl/fused32.h (std.gpu.37) for one lane, written out: its integer sums are exact in any
// order, and the terms are `fold32_term`'s, summed as the tree of std.gpu.42.
static void fold_u4i8_rows(std::vector<uchar *> &b, std::vector<int> &c, uint rows) {
    int groups = c[0], lanes = c[1], mode = c[2], soff = c[3], srow = c[4], sgrp = c[5], boff = c[6], brow = c[7], bgrp = c[8];
    int sfmt = c[9], r0 = c[10], rb = c[11], gb = c[12];
    if (lanes != 1) { printf("fold_u4i8: the replay does one lane\n"); exit(1); }
    const signed char *x[3] = {(signed char *)b[1], (signed char *)b[2], (signed char *)b[3]};
    const ushort *sc = (ushort *)b[4], *bi = (ushort *)b[5];
    const float *sx = (float *)b[6], *cx = (float *)b[7], *xs = (float *)b[8];
    float *out = (float *)b[9];
    for (uint row = 0; row < rows; row++) {
        E32Acc acc;
        e32_acc_init(acc);
        for (int g = 0; g < groups; g++) {
            const uchar *wp = b[0] + (size_t)(row + r0) * rb + (size_t)g * gb;
            int a[3] = {0, 0, 0};
            for (int pl = 0; pl < (mode == 0 ? 3 : 1); pl++)
                for (int k = 0; k < gb; k++) a[pl] += (wp[k] & 15) * x[pl][g * 2 * gb + k] + (wp[k] >> 4) * x[pl][g * 2 * gb + gb + k];
            float s = e32_scale(sc[soff + row * srow + g * sgrp], sfmt);
            float bb = e32_scale(bi[boff + row * brow + g * bgrp], sfmt);
            e32_acc_push(acc, fold32_term(mode, a[0], a[1], a[2], s, bb, sx[g], cx[g], xs[g]));
        }
        out[row] = e32_acc_done(acc);
    }
}

static int replay(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { printf("%s: cannot open\n", path); return 1; }
    Reader r;
    fseek(f, 0, SEEK_END); r.d.resize(ftell(f)); fseek(f, 0, SEEK_SET);
    if (fread(r.d.data(), 1, r.d.size(), f) != r.d.size() || memcmp(r.d.data(), "AILPLAN1", 8) != 0) { printf("%s: not a plan\n", path); return 1; }
    fclose(f);
    r.at = 8;
    std::vector<Buf> bufs(r.u32());
    for (auto &b : bufs) {
        b.name = r.str();
        uint size = r.u32();
        auto init = r.blob();
        b.mem.assign(size + 64, 0);  // slack: a kernel may read a few numbers past a short buffer's end
        memcpy(b.mem.data(), init.data(), init.size());
    }
    uint nsteps = r.u32();
    for (uint s = 0; s < nsteps; s++) {
        std::string k = r.str();
        std::vector<uchar *> b(r.u32());
        for (auto &p : b) p = bufs[r.u32()].mem.data();
        std::vector<int> c(r.u32());
        for (auto &v : c) v = (int)r.u32();
        uint n = r.u32(), tg = r.u32();
#define U64(j) ((sf_u64 *)b[j])
#define U16(j) ((ushort *)b[j])
#define F32(j) ((float *)b[j])
        if (k == "u4i8") dispatch(n, 0, [&](uint i, uint, uint) { u4i8(b[0], (signed char *)b[1], (int *)b[2], c[0], c[1], c[2], c[3], c[4], i); });
        else if (k == "rms_f64") dispatch(n, tg, [&](uint i, uint l, uint g) { rms_f64(U64(0), U64(1), U64(2), c[0], c[1], c[2], c[3], i, l, g); });
        else if (k == "rope_f64") dispatch(n, tg, [&](uint i, uint l, uint g) { rope_f64(U64(0), U64(1), U64(2), c[0], i, l, g); });
        else if (k == "add_f64") dispatch(n, tg, [&](uint i, uint l, uint g) { add_f64(U64(0), U64(1), U64(2), i, l, g); });
        else if (k == "swiglu_f64") dispatch(n, tg, [&](uint i, uint l, uint g) { swiglu_f64(U64(0), U64(1), U64(2), i, l, g); });
        else if (k == "kv_append_f16") dispatch(n, tg, [&](uint i, uint l, uint g) { kv_append_f16(U64(0), U64(1), U16(2), U16(3), c[0], c[1], i, l, g); });
        else if (k == "kv_append_f64") dispatch(n, tg, [&](uint i, uint l, uint g) { kv_append_f64(U64(0), U64(1), U64(2), U64(3), c[0], c[1], i, l, g); });
        else if (k == "attn_f16") dispatch(n, tg, [&](uint i, uint l, uint g) { attn_f16(U64(0), U16(1), U16(2), U64(3), U64(4), c[0], c[1], c[2], c[3], c[4], c[5], c[6], i, l, g); });
        else if (k == "attn_f64") dispatch(n, tg, [&](uint i, uint l, uint g) { attn_f64(U64(0), U64(1), U64(2), U64(3), U64(4), c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7], i, l, g); });
        else if (k == "attn_wide_f16") dispatch(n, tg, [&](uint i, uint l, uint g) { attn_wide_f16(U64(0), U16(1), U16(2), U64(3), U64(4), U64(5), c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7], i, l, g); });
        else if (k == "attn_scores_f16") dispatch(n, tg, [&](uint i, uint l, uint g) { attn_scores_f16(U64(0), U16(1), U64(2), c[0], c[1], c[2], c[3], c[4], c[5], c[6], i, l, g); });
        else if (k == "attn_softmax_f16") dispatch(n, tg, [&](uint i, uint l, uint g) { attn_softmax_f16(U64(0), c[0], c[1], c[2], i, l, g); });
        else if (k == "attn_blocks_f16") dispatch(n, tg, [&](uint i, uint l, uint g) { attn_blocks_f16(U16(0), U64(1), c[0], c[1], c[2], c[3], c[4], i, l, g); });
        else if (k == "attn_sum_f16") dispatch(n, tg, [&](uint i, uint l, uint g) { attn_sum_f16(U64(0), U64(1), c[0], c[1], c[2], i, l, g); });
        else if (k == "rms_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { rms_f32(F32(0), F32(1), F32(2), c[0], c[1], c[2], i, l, g); });
        else if (k == "rope_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { rope_f32(F32(0), F32(1), F32(2), c[0], i, l, g); });
        else if (k == "add_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { add_f32(F32(0), F32(1), F32(2), i, l, g); });
        else if (k == "swiglu_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { swiglu_f32(F32(0), F32(1), F32(2), i, l, g); });
        else if (k == "kv_append_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { kv_append_f32(F32(0), F32(1), U16(2), U16(3), c[0], c[1], i, l, g); });
        else if (k == "attn_scores_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { attn_scores_f32(F32(0), U16(1), F32(2), c[0], c[1], c[2], c[3], c[4], c[5], i, l, g); });
        else if (k == "attn_softmax16_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { attn_softmax16_f32(F32(0), c[0], c[1], c[2], i, l, g); });
        else if (k == "attn_softmax_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { attn_softmax_f32(F32(0), c[0], c[1], c[2], i, l, g); });
        else if (k == "attn_blocks4_f32") dispatch(n * 4, tg, [&](uint i, uint l, uint g) { attn_blocks_f32(U16(0), F32(1), c[0], c[1], c[2], c[3], c[4], i, l, g); });
        else if (k == "attn_blocks_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { attn_blocks_f32(U16(0), F32(1), c[0], c[1], c[2], c[3], c[4], i, l, g); });
        else if (k == "attn_sum_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { attn_sum_f32(F32(0), F32(1), c[0], c[1], c[2], i, l, g); });
        else if (k == "pack_planes_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { pack_planes_f32(F32(0), b[1], F32(2), F32(3), c[0], c[1], i, l, g); });
        else if (k == "fold_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { fold_f32((int *)b[0], U16(1), U16(2), F32(3), F32(4), F32(5), F32(6), c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7], c[8], c[9], c[10], c[11], i, l, g); });
        else if (k == "kv_append_at_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { kv_append_at_f32(F32(0), U16(1), U16(2), c[0], c[1], c[2], i, l, g); });
        else if (k == "swiglu_at_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { swiglu_at_f32(F32(0), F32(1), c[0], i, l, g); });
        else if (k == "rms_tok_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { rms_tok_f32(F32(0), F32(1), F32(2), c[0], c[1], c[2], c[3], i, l, g); });
        else if (k == "pack_tok_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { pack_tok_f32(F32(0), b[1], F32(2), F32(3), F32(4), c[0], c[1], c[2], c[3], c[4], c[5], c[6], i, l, g); });
        else if (k == "fold_tok_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { fold_tok_f32((int *)b[0], U16(1), U16(2), F32(3), F32(4), F32(5), F32(6), F32(7), c[0], c[1], c[2], c[3], c[4], c[5], c[6], i, l, g); });
        else if (k == "rope_tok_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { rope_tok_f32(F32(0), F32(1), F32(2), c[0], c[1], c[2], i, l, g); });
        else if (k == "kv_append_tok_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { kv_append_tok_f32(F32(0), U16(1), U16(2), c[0], c[1], c[2], c[3], i, l, g); });
        else if (k == "attn_scores_tok_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { attn_scores_tok_f32(F32(0), U16(1), F32(2), c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7], i, l, g); });
        else if (k == "attn_softmax_tok_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { attn_softmax_tok_f32(F32(0), c[0], c[1], c[2], c[3], i, l, g); });
        else if (k == "attn_blocks_tok_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { attn_blocks_tok_f32(U16(0), F32(1), c[0], c[1], c[2], c[3], c[4], c[5], i, l, g); });
        else if (k == "attn_sum_tok_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { attn_sum_tok_f32(F32(0), F32(1), c[0], c[1], c[2], c[3], i, l, g); });
        else if (k == "swiglu_tok_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { swiglu_tok_f32(F32(0), F32(1), c[0], i, l, g); });
        else if (k == "argmax_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { argmax_f32(F32(0), (int *)b[1], c[0], i, l, g); });
        else if (k == "rms_pack_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { rms_pack_f32(F32(0), F32(1), b[2], b[3], b[4], F32(5), F32(6), F32(7), c[0], c[1], c[2], c[3], c[4], c[5], c[6], i, l, g); });
        else if (k == "swiglu_pack_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { swiglu_pack_f32(F32(0), b[1], b[2], b[3], F32(4), F32(5), F32(6), c[0], c[1], c[2], c[3], c[4], i, l, g); });
        else if (k == "attn_post_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { attn_post_f32(F32(0), U16(1), b[2], b[3], b[4], F32(5), F32(6), F32(7), c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7], c[8], i, l, g); });
        else if (k == "attn_all_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { attn_all_f32(F32(0), F32(1), F32(2), U16(3), U16(4), F32(5), F32(6), b[7], b[8], b[9], F32(10), F32(11), F32(12), c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7], c[8], c[9], c[10], i, l, g); });
        else if (k == "attn_sum_pack_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { attn_sum_pack_f32(F32(0), b[1], b[2], b[3], F32(4), F32(5), F32(6), c[0], c[1], c[2], c[3], c[4], c[5], c[6], i, l, g); });
        else if (k == "fold_u4i8") fold_u4i8_rows(b, c, n / 32);
        else if (k.rfind("product_u4i8_f32_c", 0) == 0) {
            fold_u4i8_rows(b, c, c[15]);
            if (c[17]) for (int r = 0; r < c[15]; r++) F32(9)[r] = F32(10)[r] + F32(9)[r];
        }
        else if (k == "fold_rows_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { fold_rows_f32((int *)b[0], U16(1), U16(2), F32(3), F32(4), F32(5), F32(6), F32(7), c[0], c[1], c[2], c[3], c[4], i, l, g); });
        else if (k == "rope_qkv_f32") dispatch(n, tg, [&](uint i, uint l, uint g) { rope_qkv_f32(F32(0), F32(1), F32(2), U16(3), U16(4), F32(5), c[0], c[1], c[2], c[3], c[4], i, l, g); });
        else if (k == "pack_planes_f64") dispatch(n, tg, [&](uint i, uint l, uint g) { pack_planes_f64(U64(0), b[1], U64(2), U64(3), c[0], c[1], i, l, g); });
        else if (k == "fold_f64") dispatch(n, tg, [&](uint i, uint l, uint g) { fold_f64((int *)b[0], U16(1), U16(2), U64(3), U64(4), U64(5), U64(6), c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7], c[8], c[9], c[10], c[11], i, l, g); });
        else { printf("%s: no kernel %s\n", path, k.c_str()); return 1; }
    }
    uint nexp = r.u32();
    int bad = 0;
    for (uint e = 0; e < nexp; e++) {
        Buf &b = bufs[r.u32()];
        auto want = r.blob();
        if (memcmp(b.mem.data(), want.data(), want.size()) != 0) {
            size_t at = 0;
            while (b.mem[at] == want[at]) at++;
            at = at / 8 * 8;
            unsigned long long g = 0, w = 0;
            memcpy(&g, &b.mem[at], 8); memcpy(&w, &want[at], want.size() - at < 8 ? want.size() - at : 8);
            printf("%s: %s[%zu] got %016llx want %016llx\n", path, b.name.c_str(), at / 8, g, w);
            bad++;
        }
    }
    printf("%s: %u dispatches, %u buffers compared, %d differ\n", path, nsteps, nexp, bad);
    return bad != 0;
}

int main(int argc, char **argv) {
    int rc = 0;
    for (int i = 1; i < argc; i++) rc |= replay(argv[i]);
    return rc;
}
