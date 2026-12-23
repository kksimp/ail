// Runs msl/conv2d.h (std.gpu.69) as C++ and compares every output with convolutions computed in double from the definition:
// a plain one gathers each output's window, a transposed one scatters each input over the output. The buffers end with their
// last number, so under the address sanitizer a read past them fails; `out` is NaN and wider than the filters, and every
// element of their columns must be written and nothing else. test_conv2d.sh builds it for each kind and tile.
#include "msl_shim.h"
#include "conv2d.cpp.h"

static double gelu(double x) { return 0.5 * x * std::erfc(-x / std::sqrt(2.0)); }

struct Case {
    int h, w, cin, oc, kh, kw, sh, sw, ph, pw, dh, dw, oph, opw;
    bool tr, bias, gelu, res;
    float slope;
};

static int one(const Case &c, std::mt19937 &rng, double &worst) {
    std::uniform_real_distribution<float> un(-1.0f, 1.0f);
    int oh = c.tr ? (c.h - 1) * c.sh - 2 * c.ph + c.kh + c.oph : (c.h + 2 * c.ph - c.dh * (c.kh - 1) - 1) / c.sh + 1;
    int ow = c.tr ? (c.w - 1) * c.sw - 2 * c.pw + c.kw + c.opw : (c.w + 2 * c.pw - c.dw * (c.kw - 1) - 1) / c.sw + 1;
    int xs = c.cin + 3, xat = 5, os = c.oc + 2, ob = 1, wat = 3;
    int kn = c.kh * c.kw * c.cin;
    std::vector<DN_W> w(size_t(wat) + size_t(c.oc) * kn);
    std::vector<double> wv(w.size());
    for (size_t i = 0; i < w.size(); i++) {
        float v = un(rng);
#if DN_F32
        w[i] = v;
        wv[i] = v;
#else
        w[i] = as_type<ushort>(half(v));
        wv[i] = double(half(v));
#endif
    }
    std::vector<float> x(size_t(xat) + size_t(c.h * c.w - 1) * xs + c.cin, NAN), b(c.oc), res(size_t(oh * ow - 1) * os + ob + c.oc);
    std::vector<float> out(size_t(oh) * ow * os, NAN);
    auto xi = [&](int y, int z, int k) { return size_t(xat) + (size_t(y) * c.w + z) * xs + k; };
    for (int y = 0; y < c.h; y++)
        for (int z = 0; z < c.w; z++)
            for (int k = 0; k < c.cin; k++) x[xi(y, z, k)] = 2.0f * un(rng);
    for (auto &v : b) v = un(rng);
    for (auto &v : res) v = un(rng);
    std::vector<double> s(size_t(oh) * ow * c.oc, 0.0), mag(s.size(), 1.0);
    auto add = [&](int y, int z, int o, double t) { s[(size_t(y) * ow + z) * c.oc + o] += t; mag[(size_t(y) * ow + z) * c.oc + o] += std::fabs(t); };
    for (int o = 0; o < c.oc; o++)
        for (int m = 0; m < c.kh; m++)
            for (int n = 0; n < c.kw; n++)
                for (int k = 0; k < c.cin; k++) {
                    double wt = wv[size_t(wat) + size_t(o) * kn + (m * c.kw + n) * c.cin + k];
                    if (c.tr) {
                        for (int y = 0; y < c.h; y++)
                            for (int z = 0; z < c.w; z++) {
                                int a = y * c.sh + m - c.ph, d = z * c.sw + n - c.pw;
                                if (a >= 0 && a < oh && d >= 0 && d < ow) add(a, d, o, wt * x[xi(y, z, k)]);
                            }
                    } else {
                        for (int a = 0; a < oh; a++)
                            for (int d = 0; d < ow; d++) {
                                int y = a * c.sh - c.ph + m * c.dh, z = d * c.sw - c.pw + n * c.dw;
                                if (y >= 0 && y < c.h && z >= 0 && z < c.w) add(a, d, o, wt * x[xi(y, z, k)]);
                            }
                    }
                }
    int tokens = oh * ow, rows = c.oc;
    if (c.tr) {
        tokens = ((c.ph + oh - 1) / c.sh - c.ph / c.sh + 1) * ((c.pw + ow - 1) / c.sw - c.pw / c.sw + 1);
        rows = c.oc * c.sh * c.sw;
    }
    int groups = ((tokens + DN_BM - 1) / DN_BM) * ((rows + DN_BN - 1) / DN_BN);
    int flags = (c.bias ? 1 : 0) | (c.res ? 2 : 0) | (c.gelu ? 4 : 0) | (c.tr ? 8 : 0);
    float scale = 0.2f;
    run_groups(groups, [&](uint tg, uint tid, uint sg, uint lane) {
        conv2d(w.data(), x.data(), b.data(), res.data(), out.data(), c.h, c.w, c.cin, xs, xat, c.oc, c.kh, c.kw, c.sh, c.sw, c.ph, c.pw,
               c.dh, c.dw, oh, ow, os, ob, wat, flags, as_type<int>(c.slope), as_type<int>(scale), tg, tid, sg, lane);
    }, DN_NT);
    double rel = DN_HALF ? 2.0e-3 : 2.0e-6;
    int bad = 0;
    for (int p = 0; p < oh * ow; p++)
        for (int k = 0; k < os; k++) {
            float got = out[size_t(p) * os + k];
            int o = k - ob;
            if (o < 0 || o >= c.oc) {
                if (!std::isnan(got)) bad++;
                continue;
            }
            double v = s[size_t(p) * c.oc + o] + (c.bias ? double(b[o]) : 0.0);
            if (v < 0) v *= c.slope;
            if (c.gelu) v = gelu(v);
            if (c.res) v = res[size_t(p) * os + k] + double(scale) * v;
            double err = std::fabs(double(got) - v) / mag[size_t(p) * c.oc + o];
            if (!(err <= rel)) bad++;
            if (!(err <= worst)) worst = std::isnan(err) ? INFINITY : err;
        }
    if (bad)
        printf("  %d bad: %d x %d x %d -> %d, kernel %d x %d, stride %d x %d, padding %d x %d, transposed %d\n", bad, c.h, c.w, c.cin, c.oc,
               c.kh, c.kw, c.sh, c.sw, c.ph, c.pw, c.tr);
    return bad;
}

int main() {
    std::mt19937 rng(1234);
    const Case cases[] = {
        // h, w, cin, oc, kh, kw, sh, sw, ph, pw, dh, dw, oph, opw, transposed, bias, gelu, residual, slope
        {9, 11, 8, 32, 3, 3, 1, 1, 1, 1, 1, 1, 0, 0, false, true, false, false, 0.2f},     // the upscaler's
        {6, 7, 12, 64, 3, 3, 1, 1, 1, 1, 1, 1, 0, 0, false, true, false, true, 1.0f},
        {24, 5, 4, 48, 8, 1, 4, 1, 2, 0, 1, 1, 0, 0, false, true, true, false, 1.0f},      // the splitter's encoder
        {6, 5, 16, 24, 8, 1, 4, 1, 2, 0, 1, 1, 0, 0, true, true, true, false, 1.0f},       // and its upsampling
        {2, 3, 5, 7, 5, 7, 1, 1, 2, 3, 1, 1, 0, 0, false, false, false, false, 1.0f},      // a kernel wider than the picture
        {9, 8, 3, 5, 3, 2, 2, 3, 2, 1, 2, 3, 0, 0, false, true, false, false, 0.0f},       // dilation, every size different
        {4, 5, 6, 3, 5, 4, 2, 3, 1, 1, 1, 1, 1, 2, true, false, false, true, 1.0f},        // windows overlapping by parts
        {3, 3, 4, 2, 2, 2, 3, 3, 0, 0, 1, 1, 2, 1, true, true, false, false, 1.0f},        // a stride past the kernel: gaps
        {5, 4, 8, 6, 7, 6, 2, 1, 5, 4, 1, 1, 0, 0, true, true, false, false, 1.0f},        // padding past the stride
        {17, 16, 5, 135, 3, 1, 1, 1, 1, 0, 1, 1, 0, 0, false, true, false, false, 1.0f},   // past one tile each way
        {1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 1, 0, 0, false, true, false, false, 1.0f},
    };
    double worst = 0.0;
    int bad = 0;
    for (const Case &c : cases) bad += one(c, rng, worst);
    printf("conv2d f32 weights %d half %d tile %d x %d sg %d coop %d split %d: worst %.3e, %d bad\n", DN_F32, DN_HALF, DN_BM, DN_BN, DN_SG, DN_COOP, DN_SPLIT, worst, bad);
    return bad ? 1 : 0;
}
