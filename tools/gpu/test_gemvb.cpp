// Runs a lane function of msl/gemvb.h, and those of msl/gemvk.h with one argument list, as C++ (`simd_sum` is the sum of the 32
// lanes' partials) against a double-precision product of the weights `gb_w_FMT` of msl/gemmb.h gives. Built for each format by
// tools/gpu/test_gemvb.sh: FMT (gemmb.h's name), FN (its number), BN and BB (weights and bytes a block), LANE and PB (a lane
// function and its parts a block) and RPSN (its rows). Under the address sanitizer a read out of range fails. Exit 1 on a miss.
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
#include "gemvk.cpp.h"
#include "gemmb.cpp.h"
#include "gemvb.cpp.h"
#define CAT_(a, b) a##b
#define CAT(a, b) CAT_(a, b)
#define GBW CAT(gb_w_, FMT)
GK4QS_LANE(8, 32)
GK4QS_LANE(4, 32)
GK4QS_LANE(1, 16)
GK6BS_LANE(8)
GK6BS_LANE(4)
GK6BS_LANE(1)
GK8_LANE(1, 32)
GK8_LANE(4, 16)
GK8_LANE(8, 8)
#define GKB_LANE_(a, b, c, d) GKB_LANE(a, b, c, d)
GKB_LANE_(FMT, BN, BB, 1)
GKB_LANE_(FMT, BN, BB, 2)
GKB_LANE_(FMT, BN, BB, 4)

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


int main() {
    int bad = 0;
    for (int cols : {BN, 3 * BN, 2048, 2048 + BN}) for (int rows : {1, 5, 24}) for (int ks : {1, 2, 4}) for (int xh : {0, 1}) {
        int nb = cols / BN;
        std::vector<uchar> w = matrix(rows, cols);
        std::vector<float> x(cols);
        for (auto &v : x) v = float(half(un()));
        std::vector<half> h(cols);
        for (int i = 0; i < cols; i++) h[i] = half(x[i]);
        const void *xs = xh ? (const void *)h.data() : (const void *)x.data();
        std::vector<double> want(rows), size(rows);
        for (int r = 0; r < rows; r++)
            for (int c = 0; c < cols / 32; c++) {
                float v[32];
                GBW(&w[size_t(r) * nb * BB], c, v);
                for (int q = 0; q < 32; q++) {
                    want[r] += double(v[q]) * x[32 * c + q];
                    size[r] += std::fabs(double(v[q]) * x[32 * c + q]);
                }
            }
        for (int row0 = 0; row0 < rows; row0 += RPSN) {
            double got[RPSN] = {};
            for (int lane = 0; lane < 32 * ks; lane++) {
                float part[RPSN];
                LANE(w.data(), xs, xh, rows, nb, row0, lane, 32 * ks, part);
                for (int r = 0; r < RPSN; r++) got[r] += part[r];
            }
            for (int r = 0; r < RPSN; r++) {
                int row = std::min(row0 + r, rows - 1); // past the last row a lane repeats it
                if (std::fabs(got[r] - want[row]) <= 2e-6 * size[row]) continue;
                printf("format %d, %d x %d, row %d of %d, %d SIMD groups, half %d: %g, want %g\n", FN, rows, cols, r, row0, ks, xh, got[r], want[row]);
                bad++;
            }
        }
    }
    printf("lanes of format %d, %d rows: %s\n", FN, RPSN, bad ? "FAILED" : "all match");
    return bad != 0;
}
