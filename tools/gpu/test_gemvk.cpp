// Runs the lanes of the Q4_K and Q6_K float products of msl/gemvk.h as C++ (`simd_sum` is the sum of the 32 lanes' partials)
// and compares every row with a double-precision product of weights dequantised as ggml defines them, written out here from
// the format (not from the kernels). The kernels' sums are f32 in another order, so the check is a relative tolerance. Exit 1
// on a miss. Built and run by tools/gpu/test_msl.sh.
#include <cstdio>
#include <cstring>
#include <cmath>
#include <random>
#include <vector>
typedef unsigned int uint;
typedef unsigned short ushort;
typedef unsigned char uchar;
typedef unsigned long ulong;
typedef _Float16 half;
template <class T, class U> static T as_type(U u) { T t; static_assert(sizeof(T) == sizeof(U), "size"); memcpy(&t, &u, sizeof t); return t; }
static float fma(float a, float b, float c) { return std::fma(a, b, c); }
#include "msl/gemvk.h"
GK4_LANE(1)
GK4_LANE(2)
GK4_LANE(4)
GK4B_LANE(2)
GK4B_LANE(4)
GK4B_LANE(8)
GK6_LANE(8)
GK6B_LANE(1)
GK6B_LANE(2)
GK6B_LANE(4)
GK4Q_LANE(8, 8)
GK4Q_LANE(8, 32)
GK4Q_LANE(4, 8)
GK4Q_LANE(4, 32)
GK4Q_LANE(2, 16)
GK6Q_LANE(2, 16)
GK6Q_LANE(4, 16)
GK6Q_LANE(1, 8)
GK6_LANE(1)
GK6_LANE(2)
GK6_LANE(4)
typedef void (*Lane)(const uchar *, const void *, int, int, int, int, int, float *);

static std::mt19937 rng(5);
static ushort hbits(float f) { half h = (half)f; ushort u; memcpy(&u, &h, 2); return u; }
static float hval(ushort u) { half h; memcpy(&h, &u, 2); return (float)h; }

// Dequantised Q4_K block (ggml's dequantize_row_q4_K).
static void deq4(const uchar *b, double *y) {
    double d = hval(b[0] | b[1] << 8), dm = hval(b[2] | b[3] << 8);
    const uchar *q = b + 4, *qs = b + 16;
    for (int j = 0; j < 8; j++) {
        int sc, m;
        if (j < 4) { sc = q[j] & 63; m = q[j + 4] & 63; }
        else { sc = (q[j + 4] & 0xF) | ((q[j - 4] >> 6) << 4); m = (q[j + 4] >> 4) | ((q[j] >> 6) << 4); }
        for (int l = 0; l < 32; l++) {
            int nib = j % 2 == 0 ? qs[32 * (j / 2) + l] & 15 : qs[32 * (j / 2) + l] >> 4;
            y[32 * j + l] = d * sc * nib - dm * m;
        }
    }
}
// Dequantised Q6_K block (ggml's dequantize_row_q6_K).
static void deq6(const uchar *b, double *y) {
    const uchar *ql = b, *qh = b + 128;
    const signed char *sc = (const signed char *)(b + 192);
    double d = hval(b[208] | b[209] << 8);
    for (int n = 0; n < 2; n++) {
        for (int l = 0; l < 32; l++) {
            int is = l / 16;
            int q1 = ((ql[l] & 0xF) | (((qh[l] >> 0) & 3) << 4)) - 32;
            int q2 = ((ql[l + 32] & 0xF) | (((qh[l] >> 2) & 3) << 4)) - 32;
            int q3 = ((ql[l] >> 4) | (((qh[l] >> 4) & 3) << 4)) - 32;
            int q4 = ((ql[l + 32] >> 4) | (((qh[l] >> 6) & 3) << 4)) - 32;
            y[128 * n + l] = d * sc[is] * q1;
            y[128 * n + l + 32] = d * sc[is + 2] * q2;
            y[128 * n + l + 64] = d * sc[is + 4] * q3;
            y[128 * n + l + 96] = d * sc[is + 6] * q4;
        }
        ql += 64; qh += 32; sc += 8;
    }
}

static int run(int fmt, Lane lane, int rps, int rows, int nb, int xh) {
    int bs = fmt == 4 ? 144 : 210;
    std::vector<uchar> w(size_t(rows) * nb * bs);
    for (auto &b : w) b = uchar(rng());
    for (int r = 0; r < rows; r++)
        for (int k = 0; k < nb; k++) {
            uchar *b = w.data() + (size_t(r) * nb + k) * bs;
            ushort d = hbits(float(rng() % 1000) / 50000.0f + 0.001f), dm = hbits(float(rng() % 1000) / 80000.0f);
            if (fmt == 4) { b[0] = d & 255; b[1] = d >> 8; b[2] = dm & 255; b[3] = dm >> 8; }
            else { b[208] = d & 255; b[209] = d >> 8; }
        }
    std::vector<float> xf(nb * 256);
    std::vector<ushort> xb(nb * 256);
    for (int i = 0; i < nb * 256; i++) { xb[i] = hbits(float(int(rng() % 2001) - 1000) / 400.0f); xf[i] = hval(xb[i]); }
    int bad = 0;
    double worst = 0;
    std::vector<double> y(256);
    for (int row0 = 0; row0 < rows; row0 += rps) {
        std::vector<float> tot(rps, 0.0f), part(rps);
        for (int l = 0; l < 32; l++) {
            lane(w.data(), xh ? (const void *)xb.data() : (const void *)xf.data(), xh, rows, nb, row0, l, part.data());
            for (int r = 0; r < rps; r++) tot[r] += part[r];
        }
        for (int r = 0; r < rps && row0 + r < rows; r++) {
            double want = 0, mag = 0;
            for (int k = 0; k < nb; k++) {
                const uchar *b = w.data() + (size_t(row0 + r) * nb + k) * bs;
                if (fmt == 4) deq4(b, y.data()); else deq6(b, y.data());
                for (int i = 0; i < 256; i++) { want += y[i] * xf[k * 256 + i]; mag += std::fabs(y[i] * xf[k * 256 + i]); }
            }
            double e = std::fabs(tot[r] - want) / (mag + 1e-30);
            if (e > worst) worst = e;
            if (e > 1e-5) bad++;
        }
    }
    printf("Q%d_K rps %d rows %d blocks %d half x %d: worst %.2e, %d off\n", fmt, rps, rows, nb, xh, worst, bad);
    return bad;
}
int main() {
    int bad = 0;
    for (int nb : {1, 3, 4, 5, 6, 35})
        for (int xh : {0, 1}) {
            bad += run(4, gk4_lane_1, 1, 3, nb, xh);
            bad += run(4, gk4_lane_2, 2, 5, nb, xh);
            bad += run(4, gk4_lane_4, 4, 7, nb, xh);
            bad += run(4, gk4b_lane_2, 2, 5, nb, xh);
            bad += run(4, gk4b_lane_4, 4, 7, nb, xh);
            bad += run(4, gk4b_lane_8, 8, 11, nb, xh);
            bad += run(4, gk4q8_lane_8, 8, 11, nb, xh);
            bad += run(4, gk4q32_lane_8, 8, 11, nb, xh);
            bad += run(4, gk4q8_lane_4, 4, 7, nb, xh);
            bad += run(4, gk4q32_lane_4, 4, 7, nb, xh);
            bad += run(4, gk4q16_lane_2, 2, 5, nb, xh);
            bad += run(6, gk6q16_lane_2, 2, 5, nb, xh);
            bad += run(6, gk6q16_lane_4, 4, 7, nb, xh);
            bad += run(6, gk6q8_lane_1, 1, 3, nb, xh);
            bad += run(6, gk6b_lane_1, 1, 3, nb, xh);
            bad += run(6, gk6b_lane_2, 2, 5, nb, xh);
            bad += run(6, gk6b_lane_4, 4, 7, nb, xh);
            bad += run(6, gk6_lane_8, 8, 11, nb, xh);
            bad += run(6, gk6_lane_1, 1, 3, nb, xh);
            bad += run(6, gk6_lane_2, 2, 5, nb, xh);
            bad += run(6, gk6_lane_4, 4, 7, nb, xh);
        }
    printf("%s\n", bad ? "FAIL" : "all match");
    return bad != 0;
}
