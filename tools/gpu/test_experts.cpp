// Runs the SIMD-group kernels of the mixture-of-experts feed-forward (std.gpu.62: msl/expertss.h and gemmx.h's MX_MOE) and the
// lanes of msl/gemvb.h as C++ and compares them with the one-thread-a-number kernels of msl/experts.h, which run here too, and
// those with double-precision sums. Built for each format and tile by tools/gpu/test_experts.sh: FMT (gemmb.h's name), FN (its
// number), BN and BB (weights and bytes a block), LANE and PB (a lane function and its parts a block), and gemmx.h's defines.
// Under the address sanitizer an out-of-range read or write fails; the outputs start as NaN. Exit 1 on a miss.
#define SHIM_FIBERS
#include "msl_shim.h"
typedef unsigned char uchar;
typedef unsigned long ulong;
typedef V4<uchar> uchar4;
typedef V4<uchar> packed_uchar4;
typedef V4<signed char> char4;
typedef V4<signed char> packed_char4;
static uchar4 operator&(uchar4 a, uchar4 b) { return uchar4(uchar(a.x & b.x), uchar(a.y & b.y), uchar(a.z & b.z), uchar(a.w & b.w)); }
static uchar4 operator>>(uchar4 a, uchar4 b) { return uchar4(uchar(a.x >> b.x), uchar(a.y >> b.y), uchar(a.z >> b.z), uchar(a.w >> b.w)); }
static float4 fma(float4 a, float4 b, float4 c) {
    return float4(std::fma(a.x, b.x, c.x), std::fma(a.y, b.y, c.y), std::fma(a.z, b.z, c.z), std::fma(a.w, b.w, c.w));
}
static float4 operator*(float a, float4 b) { return float4(a * b.x, a * b.y, a * b.z, a * b.w); }
static float4 operator*(float4 a, float s) { return s * a; }
static float4 operator*(float4 a, float4 b) { return float4(a.x * b.x, a.y * b.y, a.z * b.z, a.w * b.w); }
static float4 operator+(float4 a, float4 b) { return float4(a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w); }
static float4 operator-(float4 a, float s) { return float4(a.x - s, a.y - s, a.z - s, a.w - s); }
static float4 operator-(float s, float4 a) { return float4(s - a.x, s - a.y, s - a.z, s - a.w); }
static float4 max(float4 a, float s) { return float4(max(a.x, s), max(a.y, s), max(a.z, s), max(a.w, s)); }
namespace precise { static float tanh(float x) { return std::tanh(x); } }
#include "gemvk.cpp.h"
#include "gemmb.cpp.h"
#include "gemvb.cpp.h"
#include "exact.cpp.h"
#include "experts.cpp.h"
#include "expertss.cpp.h"
#include "gemmx.cpp.h"
#define CAT_(a, b) a##b
#define CAT(a, b) CAT_(a, b)
#define GBW CAT(gb_w_, FMT)
#define OLD_GU CAT(experts_gu_, FMT)
#define OLD_DOWN CAT(experts_down_, FMT)
GK4QS_LANE(8, 32)
GK4QS_LANE(4, 32)
GK6BS_LANE(8)
GK6BS_LANE(2)
GK6BS_LANE(4)
GK8_LANE(8, 32)
GK8_LANE(2, 32)
GK8_LANE(4, 16)
GK8_LANE(8, 8)
#define GKB_LANE_(a, b, c, d) GKB_LANE(a, b, c, d)
GKB_LANE_(FMT, BN, BB, 4)
#define EXPERTS_(a) EXPERTS(a)
EXPERTS_(FMT)
#define S(NAME, L, PB, RPS, XH, OT) EXPERTS_S(NAME, L, BN, BB, PB, RPS, XH, OT)
S(f32s, LANE, PB, RPSN, 0, float)
S(halves, LANE, PB, RPSN, 1, half)

static std::mt19937 rng(7);
static float un() { return std::uniform_real_distribution<float>(-1.0f, 1.0f)(rng); }
static void put_half(uchar *p, float f) { half h = half(f); memcpy(p, &h, 2); }

// Random blocks whose scales are of a plausible size.
static std::vector<uchar> matrix(size_t rows, int cols) {
    std::vector<uchar> w(rows * size_t(cols / BN) * BB);
    for (auto &v : w) v = uchar(rng());
    for (size_t at = 0; at < w.size(); at += BB) {
        uchar *b = &w[at];
        if (FN == 32) for (int k = 0; k < 32; k++) { float f = 0.2f * un(); memcpy(b + 4 * k, &f, 4); }
        if (FN == 16) for (int k = 0; k < 32; k++) put_half(b + 2 * k, 0.2f * un());
        if (FN == 17) for (int k = 0; k < 32; k++) { uint u = as_type<uint>(0.2f * un()); b[2 * k] = uchar(u >> 16); b[2 * k + 1] = uchar(u >> 24); }
        if (FN == 8) put_half(b, 0.002f * un());
        if (FN == 48) b[0] = uchar(122 + rng() % 3);
        if (FN == 40 || FN == 50) put_half(b, 0.02f * un());
        if (FN == 41 || FN == 51) { put_half(b, 0.02f * un()); put_half(b + 2, 0.1f * un()); }
        if (FN == 4 || FN == 5) { put_half(b, 0.0005f * un()); put_half(b + 2, 0.002f * un()); }
        if (FN == 6) put_half(b + 208, 0.00005f * un());
        if (FN == 3) put_half(b + 108, 0.002f * un());
        if (FN == 2) { put_half(b + 80, 0.01f * un()); put_half(b + 82, 0.01f * un()); }
    }
    return w;
}

template <class T, class U> static std::vector<T> conv(const std::vector<U> &a) {
    std::vector<T> r(a.size());
    for (size_t i = 0; i < a.size(); i++) r[i] = T(a[i]);
    return r;
}

static int bad = 0;
static void same(const char *what, const std::vector<float> &a, const std::vector<float> &b, double rel) {
    double rms = 0.0, worst = 0.0;
    for (float v : a) rms += double(v) * v;
    rms = std::sqrt(rms / double(a.size())) + 1e-9;
    for (size_t i = 0; i < a.size(); i++) {
        double e = std::fabs(double(a[i]) - double(b[i])) / rms;
        if (!(e <= worst)) worst = std::isnan(e) ? INFINITY : e;
    }
    if (!(worst <= rel)) {
        printf("%s: worst %.3e of the root mean square, bound %.1e\n", what, worst, rel);
        bad++;
    }
}

static void picks(int n, int used, int ntok, int gating, bool has_sel, int norm, bool ties) {
    std::vector<float> lg(size_t(n) * ntok), sel(n), w0(size_t(used) * ntok, NAN), w1(w0);
    for (auto &v : lg) v = ties ? float(int(4.0f * un())) : 5.0f * un();
    for (auto &v : sel) v = 0.3f * un();
    std::vector<int> i0(w0.size(), -1), i1(i0);
    int hs = has_sel, sb = int(as_type<uint>(1.25f));
    for (int t = 0; t < ntok; t++) experts_pick(lg.data(), sel.data(), i0.data(), w0.data(), n, used, gating, hs, norm, sb, uint(t));
    run_groups(ntok, [&](uint tg, uint tid, uint, uint) {
        experts_pick_g(lg.data(), sel.data(), i1.data(), w1.data(), n, used, gating, hs, norm, sb, tg, tid);
    }, 64);
    if (i0 != i1 || memcmp(w0.data(), w1.data(), 4 * w0.size()) != 0) {
        printf("experts_pick_g: n %d used %d gating %d sel %d norm %d ties %d differs\n", n, used, gating, hs, norm, ties);
        bad++;
    }
}

static void feed(int n, int used, int ntok, int dim, int ffn, bool inter, int act, bool hasb) {
    int stride = inter ? 2 * ffn : ffn, goff = 0, uoff = inter ? ffn : 0, hb = hasb, npick = ntok * used;
    std::vector<uchar> wg = matrix(size_t(n) * stride, dim), wup = inter ? std::vector<uchar>() : matrix(size_t(n) * stride, dim), wd = matrix(size_t(n) * dim, ffn);
    const uchar *wu = inter ? wg.data() : wup.data();
    std::vector<float> bg(size_t(n) * stride), bu(bg.size()), bd(size_t(n) * dim);
    for (auto &v : bg) v = un();
    for (auto &v : bu) v = un();
    if (inter) bu = bg;
    for (auto &v : bd) v = un();
    std::vector<float> x(size_t(ntok) * dim), wt(npick);
    for (auto &v : x) v = float(half(un()));
    std::vector<half> xh = conv<half>(x);
    std::vector<int> ids(npick);
    for (int t = 0; t < ntok; t++)
        for (int s = 0; s < used; s++) {
            bool again = true;
            while (again) {
                // expert 1 is never picked
                ids[t * used + s] = int(rng() % uint(n));
                again = ids[t * used + s] == 1;
                for (int q = 0; q < s; q++) again = again || ids[t * used + q] == ids[t * used + s];
            }
            wt[t * used + s] = 0.5f + 0.4f * un();
        }
    size_t na = size_t(npick) * ffn, no = size_t(ntok) * dim;
    std::vector<float> a0(na, NAN), o0(no, NAN), o1(no, NAN);
    int gb = dim / BN * BB, db = ffn / BN * BB;
    for (size_t i = 0; i < na; i++) OLD_GU(wg.data(), wu, x.data(), ids.data(), a0.data(), bg.data(), bu.data(), dim, gb, ffn, used, stride, goff, uoff, act, hb, uint(i));
    // the next product's inputs are the same numbers for every kernel
    std::vector<half> ah = conv<half>(a0);
    std::vector<float> a = conv<float>(ah);
    for (size_t i = 0; i < no; i++) OLD_DOWN(wd.data(), a.data(), ids.data(), wt.data(), o0.data(), bd.data(), dim, db, ffn, used, hb, uint(i));
    {
        // the first tokens' numbers from the definition
        std::vector<float> r(dim);
        for (int k = 0; k < dim; k++) {
            double y = 0.0;
            for (int s = 0; s < used; s++) {
                double d = hasb ? bd[size_t(ids[s]) * dim + k] : 0.0;
                for (int c = 0; c < ffn / 32; c++) {
                    float v[32];
                    GBW(wd.data() + size_t(ids[s] * dim + k) * db, c, v);
                    for (int q = 0; q < 32; q++) d += double(v[q]) * a[size_t(s) * ffn + 32 * c + q];
                }
                y += wt[s] * d;
            }
            r[k] = float(y);
        }
        same("experts_down", r, std::vector<float>(o0.begin(), o0.begin() + dim), 1e-4);
    }
    int per = (ffn + RPSN - 1) / RPSN, pd = (dim + RPSN - 1) / RPSN;
    // the sums with the residual `x` added: not at all, as it is, or scaled by 0.22
    int rs = ntok % 3 == 0 ? 0 : ntok % 3 == 1 ? as_type<int>(0.22f) : 1;
    float rk = ntok % 3 == 1 ? 0.22f : 1.0f;
    auto res_plus = [&](std::vector<float> v) {
        for (size_t i = 0; rs != 0 && i < v.size(); i++) v[i] = x[i] + rk * v[i];
        return v;
    };
    // a few tokens: the SIMD-group kernels
    if (ntok <= 4) {
        for (int h : {0, 1}) {
            std::vector<half> a1(na, half(NAN));
            run_groups((npick * per + 3) / 4, [&](uint tg, uint, uint sg, uint lane) {
                if (h) experts_gu_halves(wg.data(), wu, xh.data(), ids.data(), a1.data(), bg.data(), bu.data(), dim, npick, ffn, used, stride, goff, uoff, act, hb, tg, sg, 4, lane);
                else experts_gu_f32s(wg.data(), wu, x.data(), ids.data(), a1.data(), bg.data(), bu.data(), dim, npick, ffn, used, stride, goff, uoff, act, hb, tg, sg, 4, lane);
            });
            same("experts_gu_s", a0, conv<float>(a1), 8e-3);
        }
        run_groups((ntok * pd + 3) / 4, [&](uint tg, uint, uint sg, uint lane) {
            experts_down_f32s(wd.data(), ah.data(), ids.data(), wt.data(), o1.data(), bd.data(), x.data(), dim, ntok, ffn, used, hb, rs, tg, sg, 4, lane);
        });
        same("experts_down_s", res_plus(o0), o1, 1e-4);
    }
#if MX_MOE
    // a batch: the picks by expert, then the products a tile of one expert's picks at a time
    std::vector<int> cnt(n * 33, -1), ord(npick, -1);
    int ntile = (npick + n * (MX_BM - 1)) / MX_BM, bm = MX_BM;
    std::vector<int> tl(size_t(3) * ntile, -1);
    run_groups(n, [&](uint tg, uint, uint, uint lane) { experts_count(ids.data(), cnt.data(), n, npick, tg, lane); }, 32);
    // the tiles of two sizes (`gemm_mx` does not see them here): every pick in one, no list longer than its room
    for (int sm : {8, 16}) {
        if (sm >= bm) continue;
        int nbig = (npick + n * (sm - 1)) / bm, nsmall = std::min(n * (bm / sm - 1), (npick + n * (sm - 1)) / sm);
        std::vector<int> tb(size_t(3) * nbig, -1), ts(size_t(3) * nsmall, -1), got(npick, 0);
        run_groups(n + 1, [&](uint tg, uint, uint, uint lane) {
            experts_tiles(ids.data(), cnt.data(), ord.data(), tb.data(), ts.data(), n, npick, bm, sm, nbig, nsmall, tg, lane);
        }, 32);
        for (auto *l : {&tb, &ts})
            for (size_t k = 0; k < l->size(); k += 3) {
                int c = (*l)[k + 2];
                if (c < 0 || c > (l == &tb ? bm : sm)) { printf("experts_tiles: a tile of %d\n", c); bad++; c = 0; }
                for (int q = 0; q < c; q++) {
                    int p = ord[(*l)[k + 1] + q];
                    if (ids[p] != (*l)[k]) bad++;
                    got[p]++;
                }
            }
        for (int v : got) if (v != 1) { printf("experts_tiles %d %d: a pick is in %d tiles\n", bm, sm, v); bad++; break; }
    }
    run_groups(n + 1, [&](uint tg, uint, uint, uint lane) {
        experts_tiles(ids.data(), cnt.data(), ord.data(), tl.data(), tl.data(), n, npick, bm, bm, ntile, 0, tg, lane);
    }, 32);
    std::vector<int> seen(npick, 0);
    for (int k = 0; k < ntile; k++)
        for (int q = 0; q < tl[3 * k + 2]; q++) {
            int p = ord[tl[3 * k + 1] + q];
            if (ids[p] != tl[3 * k]) bad++;
            seen[p]++;
        }
    for (int v : seen) if (v != 1) { printf("experts_tiles: a pick is in %d tiles\n", v); bad++; break; }
    int one = 1, zero = 0;
#if MX_GLU
    std::vector<MX_OT> am(na, MX_OT(NAN));
    std::vector<MX_XIN> xi = conv<MX_XIN>(x);
    run_groups((ffn + MX_OR - 1) / MX_OR * ntile, [&](uint tg, uint tid, uint sg, uint lane) {
        gemm_mx(wg.data(), wu, tl.data(), xi.data(), bg.data(), am.data(), ord.data(), bu.data(), ffn, dim, used, act, hb, stride, goff, uoff, tg, tid, sg, lane);
    });
    same("gemm_mx gate and up", a0, conv<float>(am), 2e-2);
#else
    std::vector<MX_OT> y(size_t(npick) * dim, MX_OT(NAN));
    std::vector<MX_XIN> ai = conv<MX_XIN>(a);
    run_groups((dim + MX_OR - 1) / MX_OR * ntile, [&](uint tg, uint tid, uint sg, uint lane) {
        gemm_mx(wd.data(), wd.data(), tl.data(), ai.data(), bd.data(), y.data(), ord.data(), bd.data(), dim, ffn, one, act, hb, dim, zero, zero, tg, tid, sg, lane);
    });
    std::vector<float> om(no, NAN);
    for (size_t i = 0; i < no / 4; i++) experts_sum_h((const half4 *)y.data(), wt.data(), (float4 *)om.data(), (const float4 *)x.data(), dim, used, rs, uint(i));
    same("gemm_mx down", res_plus(o0), om, 2e-2);
#endif
    (void)one; (void)zero;
#endif
}

// A lane function's rows against `gb_w_FMT`'s.
typedef void (*Lane)(const uchar *, const void *, int, int, int, int, int, int, float *);
static void lanes_of(const char *what, Lane f, int rps) {
    int rows = 2 * rps - 1;
    for (int cols : {BN, 3 * BN, 8 * BN}) for (int xh : {0, 1}) for (int ks : {1, 2}) {
        std::vector<uchar> w = matrix(rows, cols);
        std::vector<float> x(cols);
        for (auto &v : x) v = float(half(un()));
        std::vector<half> h = conv<half>(x);
        std::vector<float> want(rows), got(rows, NAN);
        for (int r = 0; r < rows; r++) {
            double s = 0.0;
            for (int c = 0; c < cols / 32; c++) {
                float v[32];
                GBW(w.data() + size_t(r) * (cols / BN) * BB, c, v);
                for (int q = 0; q < 32; q++) s += double(v[q]) * x[32 * c + q];
            }
            want[r] = float(s);
        }
        for (int row0 = 0; row0 < rows; row0 += rps) {
            std::vector<float> sum(rps, 0.0f), part(rps);
            for (int l = 0; l < 32 * ks; l++) {
                f(w.data(), xh ? (const void *)h.data() : (const void *)x.data(), xh, rows, cols / BN, row0, l, 32 * ks, part.data());
                for (int r = 0; r < rps; r++) sum[r] += part[r];
            }
            for (int r = 0; r < rps && row0 + r < rows; r++) got[row0 + r] = sum[r];
        }
        same(what, want, got, 1e-4);
    }
}

int main() {
    lanes_of("gkb lane", CAT(CAT(gkb_, FMT), _lane_4), 4);
#if FN == 8
    lanes_of("gk8_32_lane_8", gk8_32_lane_8, 8);
    lanes_of("gk8_16_lane_4", gk8_16_lane_4, 4);
    lanes_of("gk8_8_lane_8", gk8_8_lane_8, 8);
    // the formats share one check of the picks
    for (int gating : {0, 1, 2}) for (int norm : {0, 1}) for (bool sel : {false, true}) {
        picks(32, 8, 5, gating, sel, norm, false);
        picks(60, 4, 2, gating, sel, norm, true);
        picks(256, 8, 1, gating, sel, norm, false);
    }
    picks(7, 7, 3, 0, false, 1, true);
#endif
    const int d = BN == 256 ? 256 : 96;
#if MX_MOE
    feed(5, 2, 19, d, 96 + 160 * (BN == 256), true, 0, true);
    feed(3, 1, 40, d, d, false, 5, false);
#else
    for (int act : {0, 1, 4, 5}) feed(7, 3, 3, d, d, act % 2 == 0, act, act == 5);
    feed(5, 2, 1, 2 * d, 3 * d, false, 0, true);
#endif
    printf("experts %d tile %d %d %d glu %d: %s\n", FN, MX_BM, MX_BN, MX_BK, MX_GLU, bad ? "FAIL" : "all match");
    return bad != 0;
}
