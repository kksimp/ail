// std.gpu.66: msl/convwin.h run as C++ (one threadgroup at a time, 256 threads and a barrier), against convs computed in
// double: plain, snake'd, strided, dilated, transposed (phases interleaved, rows clipped), with bias and residual.
#include <barrier>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>
typedef unsigned int uint;
#define kernel
#define device
#define constant
static std::barrier<> *tg_bar;
enum class mem_flags { mem_threadgroup, mem_device };
static void threadgroup_barrier(mem_flags) { tg_bar->arrive_and_wait(); }
using std::fma;
using std::sin;
struct float4 { float x, y, z, w; };
#include "convwin.cpp.h"

struct Shape { int n, heads, k, step, xbase, ch, rj, ostride, om, oa, orows, flags, pw; };

static void run(const std::vector<float> &w, const std::vector<float> &x, const std::vector<float> &b, const std::vector<float> &sa,
                const std::vector<float> &sib, const std::vector<float> &res, std::vector<float> &out, Shape s) {
    int tiles = ((s.n + CV_TM - 1) / CV_TM) * ((s.heads + CV_TN - 1) / CV_TN);
    for (int g = 0; g < tiles; g++) {
        std::barrier bar(256);
        tg_bar = &bar;
        std::vector<std::thread> th;
        for (int l = 0; l < 256; l++)
            th.emplace_back([&, l] {
                conv_win_f32(w.data(), x.data(), b.data(), sa.data(), sib.data(), res.data(), out.data(), s.n, s.heads, s.k, s.step,
                             s.xbase, s.ch, s.rj, s.ostride, s.om, s.oa, s.orows, s.flags, s.pw, uint(g), uint(l));
            });
        for (auto &t : th) t.join();
    }
}

static float val(int i, int seed) { return float(((i * seed + 3) % 23) * 0.0625 - 0.6875); }
static int fails = 0;

// conv of `ic` -> `oc` channels, `kt` taps, stride `st`, padding `pad`, dilation `dl`, over `nt` rows (x padded with zero rows).
static void conv_case(int ic, int oc, int kt, int st, int pad, int dl, int nt, bool snake, bool res) {
    int prow = pad + dl * kt + st;  // zero rows a side
    int rows = nt + 2 * prow;
    std::vector<float> x(rows * ic, 0.0f);
    for (int t = 0; t < nt; t++)
        for (int c = 0; c < ic; c++) x[(t + prow) * ic + c] = val(t * ic + c, 11);
    std::vector<float> w(oc * kt * ic), b(oc), sa(ic), sib(ic);
    for (size_t i = 0; i < w.size(); i++) w[i] = val(int(i), 7);
    for (int o = 0; o < oc; o++) b[o] = val(o, 5);
    for (int c = 0; c < ic; c++) { sa[c] = 0.5f + 0.25f * c; sib[c] = 1.5f - 0.125f * c; }
    int n = (nt + 2 * pad - dl * (kt - 1) - 1) / st + 1;
    std::vector<float> r(n * oc), out(n * oc, -99.0f);
    for (size_t i = 0; i < r.size(); i++) r[i] = val(int(i), 13);
    Shape s{n, oc, kt * ic, st * ic, (prow - pad) * ic, ic, dl * ic, oc, 1, 0, n, (snake ? 1 : 0) | (res ? 2 : 0) | 4, oc};
    run(w, x, b, sa, sib, r, out, s);
    double worst = 0;
    for (int t = 0; t < n; t++)
        for (int o = 0; o < oc; o++) {
            double acc = b[o];
            for (int j = 0; j < kt; j++) {
                int u = t * st - pad + j * dl;
                if (u < 0 || u >= nt) continue;
                for (int c = 0; c < ic; c++) {
                    double v = val(u * ic + c, 11);
                    if (snake) { double q = std::sin(sa[c] * v); v = v + sib[c] * q * q; }
                    acc += double(w[o * kt * ic + j * ic + c]) * v;
                }
            }
            if (res) acc += r[t * oc + o];
            worst = std::fmax(worst, std::fabs(acc - out[t * oc + o]));
        }
    bool ok = worst < 1e-3;
    fails += !ok;
    printf("conv ic %d oc %d k %d stride %d pad %d dil %d rows %d snake %d res %d: max err %.2e %s\n", ic, oc, kt, st, pad, dl, nt, snake, res,
           worst, ok ? "ok" : "FAIL");
}

// transposed conv by `st` (kernel 2 st, padding st / 2) of `ic` -> `oc` over `nt` rows: heads r * oc + o over keys of rows q-1, q.
static void convt_case(int ic, int oc, int st, int nt) {
    int k = 2 * st, pad = st / 2;
    std::vector<float> wt(ic * oc * k);  // PyTorch [ic, oc, k]
    for (size_t i = 0; i < wt.size(); i++) wt[i] = val(int(i), 17);
    std::vector<float> w(st * oc * 2 * ic), b(st * oc), sa(ic), sib(ic);
    for (int r = 0; r < st; r++)
        for (int o = 0; o < oc; o++)
            for (int i = 0; i < ic; i++) {
                w[(r * oc + o) * 2 * ic + i] = wt[(i * oc + o) * k + r + st];
                w[(r * oc + o) * 2 * ic + ic + i] = wt[(i * oc + o) * k + r];
            }
    std::vector<float> bo(oc);
    for (int o = 0; o < oc; o++) bo[o] = val(o, 3);
    for (int r = 0; r < st; r++)
        for (int o = 0; o < oc; o++) b[r * oc + o] = bo[o];
    for (int c = 0; c < ic; c++) { sa[c] = 0.75f + 0.25f * c; sib[c] = 1.25f; }
    std::vector<float> x((nt + 2) * ic, 0.0f);  // one zero row a side
    for (int t = 0; t < nt; t++)
        for (int c = 0; c < ic; c++) x[(t + 1) * ic + c] = val(t * ic + c, 19);
    int orows = nt * st;
    std::vector<float> out(orows * oc, -99.0f), r(1);
    // key q (0..nt) = rows q - 1, q: output row q * st + r - pad.
    Shape s{nt + 1, st * oc, 2 * ic, ic, 0, ic, ic, oc, st, -pad, orows, 1 | 4, oc};
    run(w, x, b, sa, sib, r, out, s);
    double worst = 0;
    for (int o = 0; o < orows; o++)
        for (int c = 0; c < oc; c++) {
            double acc = bo[c];
            for (int t = 0; t < nt; t++) {
                int kk = o + pad - t * st;
                if (kk < 0 || kk >= k) continue;
                for (int i = 0; i < ic; i++) {
                    double v = val(t * ic + i, 19), q = std::sin(sa[i] * v);
                    acc += double(wt[(i * oc + c) * k + kk]) * (v + sib[i] * q * q);
                }
            }
            worst = std::fmax(worst, std::fabs(acc - out[o * oc + c]));
        }
    bool ok = worst < 1e-3;
    fails += !ok;
    printf("convT ic %d oc %d stride %d rows %d: max err %.2e %s\n", ic, oc, st, nt, worst, ok ? "ok" : "FAIL");
}

int main() {
    conv_case(3, 5, 7, 1, 3, 1, 40, false, false);
    conv_case(8, 70, 7, 1, 9, 3, 130, true, true);
    conv_case(4, 6, 8, 4, 2, 1, 150, true, false);
    conv_case(5, 3, 3, 2, 1, 2, 77, false, true);
    conv_case(16, 66, 1, 1, 0, 1, 200, true, true);
    conv_case(64, 128, 7, 1, 3, 1, 70, true, false);
    conv_case(32, 260, 3, 1, 1, 1, 300, true, true);
    convt_case(4, 6, 4, 9);
    convt_case(20, 33, 10, 7);
    convt_case(17, 5, 2, 70);
    return fails ? 1 : 0;
}
