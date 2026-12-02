// Runs the lane body of msl/gemv.h (std.gpu.52) as C++ for every lane of a SIMD group and compares the rows' dot products with a
// double-precision reference computed from the layout of MLX's packing (not from the kernel): weight = scale * nibble + bias,
// byte j of a group the columns 2j (low nibble) and 2j + 1 (high). The lanes' partial sums are added
// as `simd_sum` would (any order: the mode is not bit-exact), so the check is a relative error against the largest magnitude of
// the row's terms. Exit status 1 on a layout error or an error above 1e-5.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>
typedef unsigned int uint;
typedef unsigned short ushort;
typedef unsigned long ulong;
typedef unsigned char uchar;
#define device
#define constant const
#define thread
typedef _Float16 half;
template <class T, class U> static T as_type(U u) { T t; static_assert(sizeof(T) == sizeof(U), "size"); memcpy(&t, &u, sizeof t); return t; }
struct uchar4 { unsigned char x, y, z, w; };
struct uint4 { uint x, y, z, w; };
struct float4 {
    float x, y, z, w;
    float4() : x(0), y(0), z(0), w(0) {}
    float4(float a, float b, float c, float d) : x(a), y(b), z(c), w(d) {}
    explicit float4(uchar4 v) : x(v.x), y(v.y), z(v.z), w(v.w) {}
};
static float4 f4(float x, float y, float z, float w) { float4 r; r.x = x; r.y = y; r.z = z; r.w = w; return r; }
static float4 operator*(float4 a, float4 b) { return f4(a.x * b.x, a.y * b.y, a.z * b.z, a.w * b.w); }
static float4 operator+(float4 a, float4 b) { return f4(a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w); }
static float4 fma(float4 a, float4 b, float4 c) { return f4(std::fma(a.x, b.x, c.x), std::fma(a.y, b.y, c.y), std::fma(a.z, b.z, c.z), std::fma(a.w, b.w, c.w)); }
static float fma(float a, float b, float c) { return std::fma(a, b, c); }
#include "msl/gemv.h"

static ushort to_half(float f) { _Float16 h = (_Float16)f; return as_type<ushort>(h); }
static ushort to_bf16(float f) { return (ushort)(as_type<uint>(f) >> 16); }

static int run(int rows, int groups, int gb, int sfmt, unsigned seed) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> ux(-2.0f, 2.0f), us(0.001f, 0.05f), ub(-0.3f, 0.3f);
    int cols = groups * 2 * gb, rb = groups * gb;
    std::vector<uchar> w((size_t)rows * rb);
    for (auto &b : w) b = (uchar)(rng() & 255);
    std::vector<float> x(cols);
    for (auto &v : x) v = ux(rng);
    std::vector<ushort> sc((size_t)rows * groups), bi((size_t)rows * groups);
    std::vector<double> scd(sc.size()), bid(bi.size());
    for (size_t i = 0; i < sc.size(); i++) {
        float s = us(rng), b = ub(rng);
        sc[i] = sfmt ? to_bf16(s) : to_half(s);
        bi[i] = sfmt ? to_bf16(b) : to_half(b);
        scd[i] = sfmt ? (double)as_type<float>((uint)sc[i] << 16) : (double)as_type<_Float16>(sc[i]);
        bid[i] = sfmt ? (double)as_type<float>((uint)bi[i] << 16) : (double)as_type<_Float16>(bi[i]);
    }
    // the 16-byte alignment of the weights and of x the kernel assumes
    float4 *x4 = (float4 *)aligned_alloc(16, cols * 4);
    memcpy(x4, x.data(), cols * 4);
    uchar *wa = (uchar *)aligned_alloc(16, w.size() + 16);
    memcpy(wa, w.data(), w.size());
    int bad = 0;
    double worst = 0;
    for (int row0 = 0; row0 < rows; row0 += GEMV_RPS) {
        float tot[GEMV_RPS] = {0};
        for (int lane = 0; lane < 32; lane++) {
            float part[GEMV_RPS];
            gemv_lane(wa, x4, sc.data(), bi.data(), rows, groups, rb, gb, sfmt, row0, lane, part);
            for (int r = 0; r < GEMV_RPS; r++) tot[r] += part[r];
        }
        for (int r = 0; r < GEMV_RPS && row0 + r < rows; r++) {
            int row = row0 + r;
            double ref = 0, mag = 0;
            for (int g = 0; g < groups; g++)
                for (int k = 0; k < 2 * gb; k++) {
                    uchar byte = w[(size_t)row * rb + (size_t)g * gb + k / 2];
                    int q = k % 2 == 0 ? (byte & 15) : (byte >> 4);
                    double t = (scd[(size_t)row * groups + g] * q + bid[(size_t)row * groups + g]) * (double)x[(size_t)g * 2 * gb + k];
                    ref += t;
                    mag += fabs(t);
                }
            double err = fabs(ref - tot[r]) / (mag > 0 ? mag : 1.0);
            if (err > worst) worst = err;
            if (err > 1e-5) bad++;
        }
    }
    printf("rows %d groups %d gb %d sfmt %d: worst relative error %.2e %s\n", rows, groups, gb, sfmt, worst, bad ? "FAIL" : "ok");
    free(x4);
    free(wa);
    return bad;
}

int main() {
    int bad = 0;
    // group 64 (gb 32), group 32 (gb 16), group 128 (gb 64); group counts that leave idle lanes, a partial last row group,
    // and the model shapes (1536 wide: 24 groups of 64; 8960 wide: 140 groups)
    bad += run(8, 24, 32, 0, 1);
    bad += run(11, 24, 32, 1, 2);
    bad += run(5, 1, 16, 0, 3);
    bad += run(7, 3, 16, 1, 4);
    bad += run(9, 140, 32, 0, 5);
    bad += run(4, 7, 64, 0, 6);
    bad += run(16, 33, 32, 1, 7);
    return bad ? 1 : 0;
}
