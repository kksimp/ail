// Checks msl/sf64.h against hardware doubles: random and edge operands, every operation (std.gpu.10).
#include <cstdio>
#include <cstring>
#include <cmath>
#include <random>
#include <vector>
#include "msl/sf64.h"
static sf_u64 bits(double d) { sf_u64 u; memcpy(&u, &d, 8); return u; }
static double dbl(sf_u64 u) { double d; memcpy(&d, &u, 8); return d; }
static long fails = 0;
static void chk(const char *op, sf_u64 x, sf_u64 y, sf_u64 got, sf_u64 want) {
    bool bothnan = sf_isnan(got) && sf_isnan(want);
    if (got != want && !bothnan) {
        if (fails++ < 20) printf("FAIL %s(%016llx, %016llx): got %016llx want %016llx\n", op, (unsigned long long)x, (unsigned long long)y, (unsigned long long)got, (unsigned long long)want);
    }
}
int main() {
    std::mt19937_64 rng(12345);
    std::vector<sf_u64> edge = {0, SF_SIGN, 1, 2, 0xFFFFFFFFFFFFFul, 0x10000000000000ul, 0x000FFFFFFFFFFFFFul, SF_INF, SF_INF | SF_SIGN, SF_NAN,
        bits(1.0), bits(-1.0), bits(0.5), bits(3.0), bits(1e300), bits(1e-300), bits(1.7976931348623157e308), bits(2.2250738585072014e-308),
        bits(4.9e-324), bits(0.1), bits(1.0 / 3), bits(65504.0), bits(65520.0), bits(1e-8), bits(5.960464477539063e-08), bits(2.98e-8), bits(3.0e-8)};
    std::vector<sf_u64> vals = edge;
    for (int i = 0; i < 4000; i++) {
        sf_u64 r = rng();
        int kind = i % 5;
        if (kind == 0) vals.push_back(r);                                            // any pattern
        else if (kind == 1) vals.push_back((r & ~(0x7FFul << 52)) | ((sf_u64)(1000 + r % 48) << 52));  // near 1
        else if (kind == 2) vals.push_back((r & ~(0x7FFul << 52)) | ((sf_u64)(r % 80) << 52));         // tiny, subnormal
        else if (kind == 3) vals.push_back(bits(std::ldexp((double)(int)(r % 2001 - 1000), (int)(r >> 20) % 40 - 20)));
        else vals.push_back((r & ~(0x7FFul << 52)) | ((sf_u64)(2000 - r % 48) << 52));                 // huge
    }
    long n = 0;
    for (sf_u64 x : vals) for (sf_u64 y : vals) {
        double a = dbl(x), b = dbl(y);
        volatile double va = a, vb = b;
        chk("add", x, y, sf_add(x, y), bits(va + vb));
        chk("sub", x, y, sf_sub(x, y), bits(va - vb));
        chk("mul", x, y, sf_mul(x, y), bits(va * vb));
        chk("div", x, y, sf_div(x, y), bits(va / vb));
        chk("lt", x, y, sf_lt(x, y), va < vb);
        chk("le", x, y, sf_le(x, y), va <= vb);
        n++;
    }
    for (sf_u64 x : vals) {
        double a = dbl(x);
        chk("sqrt", x, 0, sf_sqrt(x), bits(std::sqrt(a)));
        chk("floor", x, 0, sf_floor(x), bits(std::floor(a)));
        chk("ceil", x, 0, sf_ceil(x), bits(std::ceil(a)));
        if (std::fabs(a) < 4e18) chk("to_i64", x, 0, (sf_u64)sf_to_i64(x), (sf_u64)(long long)a);
        _Float16 h = (_Float16)a;
        unsigned short hb; memcpy(&hb, &h, 2);
        if (!std::isnan(a)) chk("to_f16", x, 0, sf_to_f16(x), hb);
    }
    for (int i = 0; i < 200000; i++) {
        sf_u64 r = rng();
        long long v = (long long)(r >> (i % 63));
        if (i & 1) v = -v;
        chk("from_i64", (sf_u64)v, 0, sf_from_i64(v), bits((double)v));
        double a = std::fabs(dbl(r));
        if (i % 3 == 0) { double t = std::ldexp((double)(r % 100000), -(int)(r >> 40) % 60); chk("to_f16r", bits(t), 0, sf_to_f16(bits(t)), [&]{ _Float16 h=(_Float16)t; unsigned short hb; memcpy(&hb,&h,2); return (sf_u64)hb; }()); }
        (void)a;
        // rounding boundary cases for f16: midpoints between neighbouring halves
        if (i % 7 == 0) {
            unsigned short hb = (unsigned short)(r & 0x7BFF);
            _Float16 h1, h2; unsigned short hc = hb + 1; memcpy(&h1, &hb, 2); memcpy(&h2, &hc, 2);
            double mid = ((double)h1 + (double)h2) / 2;
            for (double t : {mid, std::nextafter(mid, 0.0), std::nextafter(mid, 1e9)}) {
                _Float16 q = (_Float16)t; unsigned short qb; memcpy(&qb, &q, 2);
                chk("to_f16mid", bits(t), 0, sf_to_f16(bits(t)), qb);
            }
        }
    }
    for (unsigned h = 0; h < 65536; h++) {
        _Float16 f; unsigned short hb = (unsigned short)h; memcpy(&f, &hb, 2);
        chk("from_f16", h, 0, sf_from_f16(h), bits((double)f));
    }
    printf("%ld operand pairs, %ld failures\n", n, fails);
    return fails != 0;
}
