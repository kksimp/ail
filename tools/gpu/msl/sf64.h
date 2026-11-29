// Software IEEE-754 binary64 for Metal (std.gpu.10, ADR 1351). Metal has no `double`, and the CPU's decode math
// is f64 (AIL `float`), so a device op that must give the CPU's bits does its arithmetic here, on the bit
// patterns held in `ulong`. Every function rounds to nearest, ties to even, handles subnormals, infinities and
// NaN (NaN results are the canonical quiet NaN), and equals hardware double arithmetic with no fused
// multiply-add. The same text compiles as C++ (tools/gpu/test_msl.sh checks it against hardware) and as MSL.
#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define SF_THREAD thread
typedef ulong sf_u64;
typedef uint sf_u32;
typedef long sf_i64;
#define SF_FN static inline
static inline void sf_mul128(sf_u64 a, sf_u64 b, SF_THREAD sf_u64 &hi, SF_THREAD sf_u64 &lo) { hi = metal::mulhi(a, b); lo = a * b; }
static inline int sf_clz(sf_u64 x) { return int(metal::clz(x)); }
#else
#define SF_THREAD
#include <stdint.h>
typedef uint64_t sf_u64;
typedef uint32_t sf_u32;
typedef int64_t sf_i64;
#define SF_FN static inline
static inline void sf_mul128(sf_u64 a, sf_u64 b, sf_u64 &hi, sf_u64 &lo) {
    unsigned __int128 p = (unsigned __int128)a * b;
    hi = (sf_u64)(p >> 64);
    lo = (sf_u64)p;
}
static inline int sf_clz(sf_u64 x) { return x == 0 ? 64 : __builtin_clzll(x); }
#endif

#define SF_NAN 0x7FF8000000000000ul
#define SF_INF 0x7FF0000000000000ul
#define SF_SIGN 0x8000000000000000ul

SF_FN bool sf_isnan(sf_u64 a) { return (a & ~SF_SIGN) > SF_INF; }

// value = (-1)^s * m * 2^(e - 62) with m in [2^62, 2^63), the bits below 2^10 being the rounding bits and the
// lowest one a sticky bit; e is the unbiased exponent.
SF_FN sf_u64 sf_pack(sf_u32 s, int e, sf_u64 m) {
    int be = e + 1023;
    if (be <= 0) {
        int sh = 1 - be;
        if (sh > 63) {
            m = (m != 0) ? 1ul : 0ul;
        } else {
            sf_u64 lost = m & ((1ul << sh) - 1ul);
            m = (m >> sh) | (lost != 0 ? 1ul : 0ul);
        }
        be = 0;
    }
    sf_u64 rb = m & 0x3FFul;
    sf_u64 q = m >> 10;
    if (rb > 0x200ul || (rb == 0x200ul && (q & 1ul) != 0)) q += 1;
    sf_u64 bits = be > 0 ? ((sf_u64(be - 1) << 52) + q) : q;
    if (bits >= SF_INF) bits = SF_INF;
    return bits | (sf_u64(s) << 63);
}

// A finite nonzero operand as (exponent, significand with bit 52 set): subnormals are normalised.
SF_FN void sf_unpack(sf_u64 a, SF_THREAD int &e, SF_THREAD sf_u64 &sig) {
    int ef = int((a >> 52) & 0x7FFul);
    sf_u64 f = a & 0xFFFFFFFFFFFFFul;
    if (ef == 0) {
        int z = sf_clz(f) - 11;  // f < 2^52: bring bit 52 up
        sig = f << z;
        e = 1 - 1023 - z;
    } else {
        sig = f | (1ul << 52);
        e = ef - 1023;
    }
}

SF_FN sf_u64 sf_add(sf_u64 a, sf_u64 b) {
    if (sf_isnan(a) || sf_isnan(b)) return SF_NAN;
    sf_u32 sa = sf_u32(a >> 63), sb = sf_u32(b >> 63);
    bool ia = (a & ~SF_SIGN) == SF_INF, ib = (b & ~SF_SIGN) == SF_INF;
    if (ia || ib) {
        if (ia && ib) return sa == sb ? a : SF_NAN;
        return ia ? a : b;
    }
    bool za = (a & ~SF_SIGN) == 0, zb = (b & ~SF_SIGN) == 0;
    if (za && zb) return (sa && sb) ? SF_SIGN : 0ul;
    if (za) return b;
    if (zb) return a;
    int ea = int((a >> 52) & 0x7FFul), eb = int((b >> 52) & 0x7FFul);
    sf_u64 ma = a & 0xFFFFFFFFFFFFFul, mb = b & 0xFFFFFFFFFFFFFul;
    if (ea == 0) ea = 1; else ma |= (1ul << 52);
    if (eb == 0) eb = 1; else mb |= (1ul << 52);
    ma <<= 10;
    mb <<= 10;
    // value = m * 2^(E - 1023 - 62)
    if (ea < eb || (ea == eb && ma < mb)) {
        sf_u64 t = ma; ma = mb; mb = t;
        int te = ea; ea = eb; eb = te;
        sf_u32 ts = sa; sa = sb; sb = ts;
    }
    int d = ea - eb;
    if (d > 0) {
        if (d > 63) mb = (mb != 0) ? 1ul : 0ul;
        else {
            sf_u64 lost = mb & ((1ul << d) - 1ul);
            mb = (mb >> d) | (lost != 0 ? 1ul : 0ul);
        }
    }
    sf_u64 r;
    if (sa == sb) r = ma + mb;
    else r = ma - mb;
    if (r == 0) return 0ul;
    int e = ea - 1023;
    // normalise so that bit 62 is the top bit
    if ((r >> 63) != 0) {
        r = (r >> 1) | (r & 1ul);
        e += 1;
    } else {
        int z = sf_clz(r) - 1;
        if (z > 0) {
            r <<= z;
            e -= z;
        }
    }
    return sf_pack(sa, e, r);
}

SF_FN sf_u64 sf_neg(sf_u64 a) { return a ^ SF_SIGN; }
SF_FN sf_u64 sf_sub(sf_u64 a, sf_u64 b) { return sf_add(a, sf_neg(b)); }

SF_FN sf_u64 sf_mul(sf_u64 a, sf_u64 b) {
    if (sf_isnan(a) || sf_isnan(b)) return SF_NAN;
    sf_u32 s = sf_u32((a ^ b) >> 63);
    bool ia = (a & ~SF_SIGN) == SF_INF, ib = (b & ~SF_SIGN) == SF_INF;
    bool za = (a & ~SF_SIGN) == 0, zb = (b & ~SF_SIGN) == 0;
    if (ia || ib) {
        if (za || zb) return SF_NAN;
        return SF_INF | (sf_u64(s) << 63);
    }
    if (za || zb) return sf_u64(s) << 63;
    int ea, eb;
    sf_u64 sga, sgb;
    sf_unpack(a, ea, sga);
    sf_unpack(b, eb, sgb);
    sf_u64 hi, lo;
    sf_mul128(sga, sgb, hi, lo);  // in [2^104, 2^106)
    int e = ea + eb;
    sf_u64 m, st;
    if ((hi >> 41) != 0) {  // bit 105
        m = (hi << 21) | (lo >> 43);
        st = lo & ((1ul << 43) - 1ul);
        e += 1;
    } else {
        m = (hi << 22) | (lo >> 42);
        st = lo & ((1ul << 42) - 1ul);
    }
    if (st != 0) m |= 1ul;
    return sf_pack(s, e, m);
}

SF_FN sf_u64 sf_div(sf_u64 a, sf_u64 b) {
    if (sf_isnan(a) || sf_isnan(b)) return SF_NAN;
    sf_u32 s = sf_u32((a ^ b) >> 63);
    bool ia = (a & ~SF_SIGN) == SF_INF, ib = (b & ~SF_SIGN) == SF_INF;
    bool za = (a & ~SF_SIGN) == 0, zb = (b & ~SF_SIGN) == 0;
    if (ia) return ib ? SF_NAN : (SF_INF | (sf_u64(s) << 63));
    if (ib) return sf_u64(s) << 63;
    if (zb) return za ? SF_NAN : (SF_INF | (sf_u64(s) << 63));
    if (za) return sf_u64(s) << 63;
    int ea, eb;
    sf_u64 sga, sgb;
    sf_unpack(a, ea, sga);
    sf_unpack(b, eb, sgb);
    int e = ea - eb;
    sf_u64 rem = sga;
    if (sga < sgb) {
        rem <<= 1;
        e -= 1;
    }
    sf_u64 q = 0;
    for (int i = 0; i < 63; i++) {
        q <<= 1;
        if (rem >= sgb) {
            rem -= sgb;
            q |= 1ul;
        }
        rem <<= 1;
    }
    if (rem != 0) q |= 1ul;
    return sf_pack(s, e, q);
}

SF_FN sf_u64 sf_sqrt(sf_u64 a) {
    if (sf_isnan(a)) return SF_NAN;
    if ((a & ~SF_SIGN) == 0) return a;
    if ((a >> 63) != 0) return SF_NAN;
    if (a == SF_INF) return a;
    int e;
    sf_u64 sig;
    sf_unpack(a, e, sig);
    if ((e & 1) != 0) {
        sig <<= 1;
        e -= 1;
    }
    // N = sig * 2^72 (a 128-bit number with high word sig << 8); r = floor(sqrt(N)) in [2^62, 2^63)
    sf_u64 nh = sig << 8;
    sf_u64 r = 0;
    for (int bit = 62; bit >= 0; bit--) {
        sf_u64 c = r | (1ul << bit);
        sf_u64 hi, lo;
        sf_mul128(c, c, hi, lo);
        if (hi < nh || (hi == nh && lo == 0)) r = c;
    }
    sf_u64 hi, lo;
    sf_mul128(r, r, hi, lo);
    if (hi != nh || lo != 0) r |= 1ul;
    return sf_pack(0, e / 2, r);
}

// 1 when a < b (false with a NaN), -0 equal to +0.
SF_FN bool sf_lt(sf_u64 a, sf_u64 b) {
    if (sf_isnan(a) || sf_isnan(b)) return false;
    if (((a | b) & ~SF_SIGN) == 0) return false;
    bool na = (a >> 63) != 0, nb = (b >> 63) != 0;
    if (na != nb) return na;
    return na ? (a > b) : (a < b);
}
SF_FN bool sf_gt(sf_u64 a, sf_u64 b) { return sf_lt(b, a); }
SF_FN bool sf_le(sf_u64 a, sf_u64 b) { return !sf_isnan(a) && !sf_isnan(b) && !sf_lt(b, a); }
SF_FN bool sf_ge(sf_u64 a, sf_u64 b) { return sf_le(b, a); }

SF_FN sf_u64 sf_abs(sf_u64 a) { return a & ~SF_SIGN; }

// The double of a 64-bit integer (rounded to nearest even).
SF_FN sf_u64 sf_from_i64(sf_i64 v) {
    if (v == 0) return 0ul;
    sf_u32 s = v < 0 ? 1u : 0u;
    sf_u64 mag = v < 0 ? (sf_u64(0) - sf_u64(v)) : sf_u64(v);
    int t = 63 - sf_clz(mag);
    sf_u64 m;
    if (t <= 62) m = mag << (62 - t);
    else m = (mag >> 1) | (mag & 1ul);
    return sf_pack(s, t, m);
}

// The double of the half-precision number with bits `h`, exactly.
SF_FN sf_u64 sf_from_f16(sf_u32 h) {
    sf_u32 s = (h >> 15) & 1u;
    int ex = int((h >> 10) & 31u);
    sf_u64 f = h & 1023u;
    if (ex == 31) return f != 0 ? SF_NAN : (SF_INF | (sf_u64(s) << 63));
    if (ex == 0) {
        if (f == 0) return sf_u64(s) << 63;
        ex = 1;
    } else {
        f |= 1024ul;
    }
    int t = 63 - sf_clz(f);
    return sf_pack(s, t + ex - 25, f << (62 - t));
}

// The integer part of `a` toward zero, as an integer; for |a| < 2^62 (a NaN or larger value gives 0).
SF_FN sf_i64 sf_to_i64(sf_u64 a) {
    int ef = int((a >> 52) & 0x7FFul);
    if (ef < 1023 || ef > 1023 + 61) return 0;
    sf_u64 sig = (a & 0xFFFFFFFFFFFFFul) | (1ul << 52);
    int sh = ef - 1023 - 52;
    sf_u64 mag = sh >= 0 ? (sig << sh) : (sig >> (-sh));
    return (a >> 63) != 0 ? -sf_i64(mag) : sf_i64(mag);
}

// floor and ceil of a finite or infinite `a`.
SF_FN sf_u64 sf_floor(sf_u64 a) {
    int ef = int((a >> 52) & 0x7FFul);
    if (ef >= 1023 + 52) return a;  // integral already, or inf/NaN
    bool neg = (a >> 63) != 0;
    if (ef < 1023) {  // |a| < 1
        if ((a & ~SF_SIGN) == 0) return a;
        return neg ? 0xBFF0000000000000ul : 0ul;
    }
    int sh = 1023 + 52 - ef;
    sf_u64 mask = (1ul << sh) - 1ul;
    if ((a & mask) == 0) return a;
    sf_u64 t = a & ~mask;
    if (neg) return sf_sub(t, 0x3FF0000000000000ul);
    return t;
}
SF_FN sf_u64 sf_ceil(sf_u64 a) { return sf_neg(sf_floor(sf_neg(a))); }

// Rounds `a` to half precision (nearest, ties to even; overflow gives infinity), as the 16 bits.
SF_FN sf_u32 sf_to_f16(sf_u64 a) {
    sf_u32 s = sf_u32(a >> 63) << 15;
    if (sf_isnan(a)) return s | 0x7E00u;
    sf_u64 ab = a & ~SF_SIGN;
    if (ab >= SF_INF) return s | 0x7C00u;
    if (ab == 0) return s;
    int e;
    sf_u64 sig;
    sf_unpack(a, e, sig);  // value = sig * 2^(e - 52)
    // half normal: 2^-14 <= v < 65520 rounding; subnormal step is 2^-24.
    int shift = 42;  // drop 52 - 10 bits for a normal result
    int he = e + 15;
    if (he <= 0) shift += 1 - he;
    if (shift > 63) return s;
    sf_u64 q = sig >> shift;
    sf_u64 rem = sig & ((1ul << shift) - 1ul);
    sf_u64 mid = 1ul << (shift - 1);
    if (rem > mid || (rem == mid && (q & 1ul) != 0)) q += 1;
    sf_u32 bits;
    if (he > 0) {
        // q has bit 10 set (1024..2048); the exponent field is he, a carry into bit 11 bumps it
        sf_u64 v = (sf_u64(he - 1) << 10) + q;
        if (v >= 0x7C00ul) return s | 0x7C00u;
        bits = sf_u32(v);
    } else {
        bits = sf_u32(q);  // a carry to 1024 is the smallest normal number
    }
    return s | bits;
}

// ---- exp: fdlibm's e_exp.c as compiler/rt/native/math.ail float_exp (and fm_exp_dd for |x| >= 700 or NaN) has it,
// step for step, so `exp` on the device and `x.exp()` on any host give one result.
#define SF_LN2HI 0x3FE62E42FEE00000ul
#define SF_LN2LO 0x3DEA39EF35793C76ul
#define SF_INVLN2 0x3FF71547652B82FEul
#define SF_P1 0x3FC555555555553Eul
#define SF_P2 0xBF66C16C16BEBD93ul
#define SF_P3 0x3F11566AAF25DE2Cul
#define SF_P4 0xBEBBBD41C5D26BF1ul
#define SF_P5 0x3E66376972BEA4D0ul
#define SF_T700 0x4085E00000000000ul
#define SF_TSMALL 0x3E30000000000000ul
#define SF_T034 0x3FD62E42FEFA39EFul
#define SF_T104 0x3FF0A2B23F3BAB73ul
#define SF_OVER 0x40862E42FEFA39EFul
#define SF_UNDER 0xC0874910D52D3052ul
#define SF_HALF 0x3FE0000000000000ul
#define SF_ONE 0x3FF0000000000000ul
#define SF_TWO 0x4000000000000000ul
#define SF_NEG1E300 0xFE37E43C8800759Cul

// 2^k as a double for -1022 <= k <= 1023.
SF_FN sf_u64 sf_pow2(int k) { return sf_u64(k + 1023) << 52; }

// y * 2^k in steps that keep every factor normal.
SF_FN sf_u64 sf_ldexp(sf_u64 y, int k) {
    sf_u64 r = y;
    int n = k;
    while (n > 1000) { r = sf_mul(r, sf_pow2(1000)); n -= 1000; }
    while (n < -1000) { r = sf_mul(r, sf_pow2(-1000)); n += 1000; }
    return sf_mul(r, sf_pow2(n));
}

// c = r - t * (P1 + t * (P2 + t * (P3 + t * (P4 + t * P5)))) with t = r * r.
SF_FN sf_u64 sf_exp_c(sf_u64 r) {
    sf_u64 t = sf_mul(r, r);
    sf_u64 u = sf_add(SF_P4, sf_mul(t, SF_P5));
    u = sf_add(SF_P3, sf_mul(t, u));
    u = sf_add(SF_P2, sf_mul(t, u));
    u = sf_add(SF_P1, sf_mul(t, u));
    return sf_sub(r, sf_mul(t, u));
}

SF_FN sf_u64 sf_exp(sf_u64 x) {
    if (sf_isnan(x)) return x;
    sf_u64 ax = sf_abs(x);
    bool big = !sf_lt(ax, SF_T700);
    if (big) {
        if (sf_gt(x, SF_OVER)) return SF_INF;
        if (sf_lt(x, SF_UNDER)) return 0ul;
    }
    if (!big && sf_lt(ax, SF_TSMALL)) return sf_add(SF_ONE, x);
    if (!big && sf_le(ax, SF_T034)) {
        sf_u64 r = sf_sub(x, SF_SIGN);  // x - (-0.0)
        sf_u64 c = sf_exp_c(r);
        sf_u64 q = sf_div(sf_mul(r, c), sf_sub(c, SF_TWO));
        return sf_sub(SF_ONE, sf_sub(q, r));
    }
    sf_u64 kf;
    bool pos = sf_gt(x, 0ul);
    if (!big && sf_lt(ax, SF_T104)) {
        kf = pos ? SF_ONE : (SF_ONE | SF_SIGN);
    } else if (pos) {
        kf = sf_floor(sf_add(sf_mul(SF_INVLN2, x), SF_HALF));
    } else {
        kf = sf_ceil(sf_sub(sf_mul(SF_INVLN2, x), SF_HALF));
    }
    int k = int(sf_to_i64(kf));
    sf_u64 hi = sf_sub(x, sf_mul(kf, SF_LN2HI));
    sf_u64 lo = sf_mul(kf, SF_LN2LO);
    if (big) lo = sf_sub(lo, 0ul);
    sf_u64 r = sf_sub(hi, lo);
    sf_u64 c = sf_exp_c(r);
    sf_u64 y = sf_sub(SF_ONE, sf_sub(sf_sub(lo, sf_div(sf_mul(r, c), sf_sub(SF_TWO, c))), hi));
    if (big) return sf_ldexp(y, k);
    return sf_mul(y, sf_pow2(k));
}

// The double of the single-precision number with bits `f`, exactly (a bfloat16 is the number whose bits are `h << 16`).
SF_FN sf_u64 sf_from_f32(sf_u32 f) {
    sf_u32 s = (f >> 31) & 1u;
    int ex = int((f >> 23) & 255u);
    sf_u64 fr = f & 0x7FFFFFu;
    if (ex == 255) return fr != 0 ? SF_NAN : (SF_INF | (sf_u64(s) << 63));
    if (ex == 0) {
        if (fr == 0) return sf_u64(s) << 63;
        ex = 1;
    } else {
        fr |= 0x800000ul;
    }
    int t = 63 - sf_clz(fr);
    return sf_pack(s, t + ex - 150, fr << (62 - t));
}
SF_FN sf_u64 sf_from_bf16(sf_u32 h) { return sf_from_f32(h << 16); }
