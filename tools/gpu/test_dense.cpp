// Runs msl/dense.h (std.gpu.68) as C++ and compares every output with double-precision references written from the
// definition. A threadgroup is 128 threads (32 for `dense_probs`) that meet at every `threadgroup_barrier`; a SIMD group is 32
// of them, each lane holding two numbers of an 8 x 8 matrix (row `coord_m()`, columns `coord_n()` and the next), Apple's
// layout, as in test_gemmx.cpp. `out` is NaN and larger than the product's slice: every element of the slice must be written
// and nothing else. test_dense.sh builds it under the address sanitizer for each kind and tile. Exit status 1 past a bound.
#include "msl_shim.h"
#include "dense.cpp.h"

static double gelu(double x) { return 0.5 * x * std::erfc(-x / std::sqrt(2.0)); }

struct Case { int rows, cols, ntok, wat, ostride, obase; bool hasb, add = false; };

// `one`: `dense_gemv`, for one token.
static int product(const Case &cs, std::mt19937 &rng, double &worst, bool one = false) {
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
    if (DN_BF16 && !DN_HALF && !DN_COOP)  // and activations beyond it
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
    if (one)
        run_groups((cs.rows + 1) / 2, [&](uint tg, uint, uint sg, uint lane) {
            dense_gemv(w.data(), x.data(), bias.data(), out.data(), cs.rows, cs.cols, cs.ntok, cs.wat, hb, cs.ostride, cs.obase,
                       cs.add ? 1 : 0, tg, sg, lane);
        }, 256);
#if DN_COOP
    else run_groups(groups, [&](uint tg, uint tid, uint sg, uint) {
        dense_coop(w.data(), x.data(), bias.data(), out.data(), cs.rows, cs.cols, cs.ntok, cs.wat, hb, cs.ostride, cs.obase,
                   cs.add ? 1 : 0, tg, tid, sg);
    }, 256);
#else
    else run_groups(groups, [&](uint tg, uint tid, uint sg, uint lane) {
        dense_gemm(w.data(), x.data(), bias.data(), out.data(), cs.rows, cs.cols, cs.ntok, cs.wat, hb, cs.ostride, cs.obase,
                   cs.add ? 1 : 0, tg, tid, sg, lane);
    }, DN_NT);
#endif
    double rel = DN_HALF || (DN_COOP && !DN_SPLIT) ? 2.0e-3 : 2.0e-6;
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

#if !DN_SG && !DN_COOP
// `dense_pack` then `dense_packed` (std.gpu.71): the packed matrix is written from number `pat` of a buffer of NaN patterns that
// ends with its last number, and the product must be the reference's as `dense_gemm`'s is. The weights are exact in f32
// whatever DN_HALF says.
static int packed(const Case &cs, int pat, std::mt19937 &rng, double &worst) {
    std::uniform_real_distribution<float> un(-1.0f, 1.0f);
    std::vector<ushort> w(size_t(cs.wat) + size_t(cs.rows) * cs.cols);
    std::vector<double> wv(w.size());
    for (size_t i = 0; i < w.size(); i++) {
        float v = un(rng);
        if (DN_BF16 && i % 7 == 0) v *= 1.0e-12f;
        w[i] = DN_BF16 ? ushort(as_type<uint>(v) >> 16) : as_type<ushort>(half(v));
        wv[i] = DN_BF16 ? double(as_type<float>(uint(w[i]) << 16)) : double(as_type<half>(w[i]));
    }
    int n = (cs.rows + 31) / 32 * 32 * ((cs.cols + 7) / 8 * 8);
    std::vector<ushort> pk(size_t(pat) + n, ushort(0x7e00));
    // more threads than numbers, as a grid rounded up to whole threadgroups has
    for (int i = 0; i < n + 37; i++) dense_pack(w.data(), pk.data(), cs.rows, cs.cols, cs.wat, pat, n, uint(i));
    int bad = 0;
    for (int i = 0; i < pat; i++)
        if (pk[i] != 0x7e00) bad++;
    std::vector<float> x(size_t(cs.ntok) * cs.cols), bias(cs.rows);
    for (auto &v : x) v = 2.0f * un(rng);
    for (auto &v : bias) v = un(rng);
    if (DN_BF16)
        for (int t = 0; t < cs.ntok; t++) x[size_t(t) * cs.cols + t % cs.cols] = 1.0e6f * un(rng);
    std::vector<float> out(size_t(cs.ntok) * cs.ostride, NAN);
    std::vector<double> was(out.size(), 0.0);
    if (cs.add)
        for (size_t i = 0; i < out.size(); i++) {
            int r = int(i % size_t(cs.ostride)) - cs.obase;
            if (r >= 0 && r < cs.rows) was[i] = out[i] = 4.0f * un(rng);
        }
    int groups = (cs.rows + 31) / 32 * ((cs.ntok + 31) / 32);
    run_groups(groups, [&](uint tg, uint, uint, uint lane) {
        dense_packed(pk.data(), x.data(), bias.data(), out.data(), cs.rows, cs.cols, cs.ntok, pat, cs.hasb ? 1 : 0, cs.ostride, cs.obase,
                     cs.add ? 1 : 0, tg, lane);
    }, 32);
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
            if (!(err <= 2.0e-6)) bad++;
            if (!(err <= worst)) worst = std::isnan(err) ? INFINITY : err;
        }
    return bad;
}
#endif

#if !DN_SG && !DN_COOP
// `dense_pack_q8` then `dense_packed_q8` (std.gpu.71): a Q8_0 matrix from byte `wat`, packed from byte `pat` (even) of a buffer
// of 0x5a that ends with its last byte; the sums against d * q in double precision.
static int packed_q8(const Case &cs, int pat, std::mt19937 &rng, double &worst) {
    std::uniform_real_distribution<float> un(-1.0f, 1.0f);
    int blocks = cs.cols / 32;
    std::vector<uchar> w(size_t(cs.wat) + size_t(cs.rows) * blocks * 34);
    std::vector<double> wv(size_t(cs.rows) * cs.cols);
    for (int r = 0; r < cs.rows; r++)
        for (int b = 0; b < blocks; b++) {
            uchar *blk = &w[size_t(cs.wat) + (size_t(r) * blocks + b) * 34];
            half d = half(0.01f + 0.01f * std::fabs(un(rng)));
            memcpy(blk, &d, 2);
            for (int k = 0; k < 32; k++) {
                int q = int(rng() % 255) - 127;
                blk[2 + k] = uchar((signed char)q);
                wv[size_t(r) * cs.cols + b * 32 + k] = double(d) * q;
            }
        }
    int n = (cs.rows + 31) / 32 * blocks * 1088;
    std::vector<uchar> pk(size_t(pat) + n, uchar(0x5a));
    for (int i = 0; i < n + 37; i++) dense_pack_q8(w.data(), pk.data(), cs.rows, cs.cols, cs.wat, pat, n, uint(i));
    int bad = 0;
    for (int i = 0; i < pat; i++)
        if (pk[i] != 0x5a) bad++;
    std::vector<float> x(size_t(cs.ntok) * cs.cols), bias(cs.rows);
    for (auto &v : x) v = 2.0f * un(rng);
    for (auto &v : bias) v = un(rng);
    std::vector<float> out(size_t(cs.ntok) * cs.ostride, NAN);
    std::vector<double> was(out.size(), 0.0);
    if (cs.add)
        for (size_t i = 0; i < out.size(); i++) {
            int r = int(i % size_t(cs.ostride)) - cs.obase;
            if (r >= 0 && r < cs.rows) was[i] = out[i] = 4.0f * un(rng);
        }
    int groups = (cs.rows + 31) / 32 * ((cs.ntok + 31) / 32);
    run_groups(groups, [&](uint tg, uint, uint, uint lane) {
        dense_packed_q8(pk.data(), x.data(), bias.data(), out.data(), cs.rows, cs.cols, cs.ntok, pat, cs.hasb ? 1 : 0, cs.ostride,
                        cs.obase, cs.add ? 1 : 0, tg, lane);
    }, 32);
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
                double term = wv[size_t(r) * cs.cols + k] * double(x[size_t(t) * cs.cols + k]);
                s += term;
                mag += std::fabs(term);
            }
            if (DN_GELU) s = gelu(s);
            s += was[size_t(t) * cs.ostride + c];
            mag += std::fabs(was[size_t(t) * cs.ostride + c]);
            double err = std::fabs(double(got) - s) / (mag + 1e-30);
            if (!(err <= 2.0e-6)) bad++;
            if (!(err <= worst)) worst = std::isnan(err) ? INFINITY : err;
        }
    return bad;
}
#endif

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
        {70, 40, 37, 1, 75, 3, true, true}, {130, 33, 6, 0, 130, 0, false, true}, {270, 21, 131, 1, 271, 1, true},
        {150, 96, 170, 4, 150, 0, true},    {1100, 20, 70, 0, 1100, 0, true},
    };
    double worst = 0.0;
    int bad = 0;
    for (const Case &cs : cases) bad += product(cs, rng, worst);
    printf("%s bf16 %d half %d split %d gelu %d tile %d x %d wm %d sg %d: worst %.3e, %d bad\n", DN_COOP ? "dense_coop" : "dense_gemm",
           DN_BF16, DN_HALF, DN_SPLIT, DN_GELU, DN_BM, DN_BN, DN_WM, DN_SG, worst, bad);
#if !DN_SG && !DN_COOP
    double wp = 0.0;
    int bp = 0, pat = 0;
    for (const Case &cs : cases) bp += packed(cs, pat++ * 3, rng, wp);
    printf("dense_packed bf16 %d gelu %d: worst %.3e, %d bad\n", DN_BF16, DN_GELU, wp, bp);
    bad += bp;
#endif
#if !DN_SG && !DN_COOP
    const Case q8s[] = {
        {70, 64, 37, 0, 70, 0, true}, {64, 96, 32, 3, 64, 0, false}, {130, 32, 5, 1, 200, 40, true},
        {33, 160, 70, 5, 40, 3, true, true}, {1, 32, 1, 0, 1, 0, true}, {100, 320, 9, 2, 100, 0, false, true},
    };
    double wq = 0.0;
    int bq = 0, qat = 0;
    for (const Case &cs : q8s) bq += packed_q8(cs, qat++ * 2, rng, wq);
    printf("dense_packed_q8 gelu %d: worst %.3e, %d bad\n", DN_GELU, wq, bq);
    bad += bq;
#endif
    const Case ones[] = {
        {5, 2100, 1, 3, 5, 0, true},  {4, 2048, 1, 0, 9, 4, false}, {7, 4099, 1, 1, 8, 1, true, true}, {1, 1, 1, 5, 1, 0, true},
        {3, 6, 1, 0, 3, 0, false, true}, {2, 261, 1, 2, 2, 0, true},
    };
    double w1 = 0.0;
    int b1 = 0;
    for (const Case &cs : ones) b1 += product(cs, rng, w1, true);
    printf("dense_gemv bf16 %d half %d gelu %d: worst %.3e, %d bad\n", DN_BF16, DN_HALF, DN_GELU, w1, b1);
    bad += b1;
    if (DN_GELU) {
        bad += gelus();
        bad += probs(3, 150, 64, 4, 2, 0.125f, rng);
        bad += probs(2, 20, 40, 2, 0, 0.5f, rng);
        bad += probs(1, 1, 8, 1, 0, 1.0f, rng);
    }
    return bad ? 1 : 0;
}
