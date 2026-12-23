// Float products of GGUF matrices in the formats gemvk.h has no kernel for, by 1 or by up to 8 vectors (std.gpu.53):
// `out[t][at + row] = res[at + row] + sum_c w[row][c] * x[t][c]`. The weights stay in the file's blocks. One thread makes a
// row for all the tokens of its tile: it dequantises 32 weights in registers (`gb_w_FMT`), then adds their products with
// fused multiply-adds for each token, so a weight is read once a tile. No SIMD-group operations. The sums are in the GPU's
// order (no bit promise; the CPU agrees to f32 rounding).
//
// A row is chunks of 32 weights. Q8_0, Q4_0, Q4_1, Q5_0 and Q5_1 have a block a chunk; Q2_K, Q3_K and Q5_K 8 chunks a block
// of 256; F32, F16 and BF16 are plain numbers. The layouts are ggml's (ggml-quants.c, MIT).
#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#endif

typedef device const uchar *GbPtr;

static inline float gb_half(GbPtr p) { return float(as_type<half>(((device const ushort *)p)[0])); }

static inline void gb_w_f32(GbPtr r, int c, thread float *w) {
    device const float *p = (device const float *)r + 32 * c;
    for (int i = 0; i < 32; i++) w[i] = p[i];
}

static inline void gb_w_f16(GbPtr r, int c, thread float *w) {
    device const half *p = (device const half *)r + 32 * c;
    for (int i = 0; i < 32; i++) w[i] = float(p[i]);
}

static inline void gb_w_bf16(GbPtr r, int c, thread float *w) {
    device const ushort *p = (device const ushort *)r + 32 * c;
    for (int i = 0; i < 32; i++) w[i] = as_type<float>(uint(p[i]) << 16);
}

// Q8_0, 34 bytes: d (half), 32 signed bytes.
static inline void gb_w_q8_0(GbPtr r, int c, thread float *w) {
    GbPtr b = r + 34 * c;
    float d = gb_half(b);
    device const char *q = (device const char *)(b + 2);
    for (int i = 0; i < 32; i++) w[i] = d * float(q[i]);
}

// Q4_0, 18 bytes: d, then 16 bytes with weight i in the low nibble of byte i and weight 16 + i in the high one, less 8.
static inline void gb_w_q4_0(GbPtr r, int c, thread float *w) {
    GbPtr b = r + 18 * c;
    float d = gb_half(b);
    for (int i = 0; i < 16; i++) {
        int v = int(b[2 + i]);
        w[i] = d * float((v & 15) - 8);
        w[16 + i] = d * float((v >> 4) - 8);
    }
}

// Q4_1, 20 bytes: d, m, the nibbles: d * q + m.
static inline void gb_w_q4_1(GbPtr r, int c, thread float *w) {
    GbPtr b = r + 20 * c;
    float d = gb_half(b), m = gb_half(b + 2);
    for (int i = 0; i < 16; i++) {
        int v = int(b[4 + i]);
        w[i] = fma(d, float(v & 15), m);
        w[16 + i] = fma(d, float(v >> 4), m);
    }
}

// Q5_0, 22 bytes: d, the 32 fifth bits, the nibbles, less 16.
static inline void gb_w_q5_0(GbPtr r, int c, thread float *w) {
    GbPtr b = r + 22 * c;
    float d = gb_half(b);
    for (int i = 0; i < 16; i++) {
        int v = int(b[6 + i]);
        int h0 = (int(b[2 + i / 8]) >> (i % 8)) & 1, h1 = (int(b[4 + i / 8]) >> (i % 8)) & 1;
        w[i] = d * float((v & 15) + 16 * h0 - 16);
        w[16 + i] = d * float((v >> 4) + 16 * h1 - 16);
    }
}

// Q5_1, 24 bytes: d, m, the fifth bits, the nibbles: d * q + m.
static inline void gb_w_q5_1(GbPtr r, int c, thread float *w) {
    GbPtr b = r + 24 * c;
    float d = gb_half(b), m = gb_half(b + 2);
    for (int i = 0; i < 16; i++) {
        int v = int(b[8 + i]);
        int h0 = (int(b[4 + i / 8]) >> (i % 8)) & 1, h1 = (int(b[6 + i / 8]) >> (i % 8)) & 1;
        w[i] = fma(d, float((v & 15) + 16 * h0), m);
        w[16 + i] = fma(d, float((v >> 4) + 16 * h1), m);
    }
}

// MXFP4, 17 bytes: an exponent e, then the codes placed as Q4_0's: a sign and one of 0, 1, 2, 3, 4, 6, 8, 12, times 2^(e - 128).
static inline void gb_w_mxfp4(GbPtr r, int c, thread float *w) {
    GbPtr b = r + 17 * c;
    uint e = uint(b[0]);
    float d = as_type<float>(e < 2u ? 0x00200000u << e : (e - 1u) << 23);
    for (int i = 0; i < 32; i++) {
        int v = i < 16 ? int(b[1 + i]) & 15 : int(b[1 + i - 16]) >> 4;
        int k = v & 7;
        float m = float(k < 5 ? k : k == 5 ? 6 : k == 6 ? 8 : 12);
        w[i] = (v > 7 ? -d : d) * m;
    }
}

// Q5_K, 176 bytes: d and dmin (halves), 12 bytes of 6-bit scales and mins of 8 sub-blocks of 32 (as Q4_K's), 32 bytes of
// fifth bits (bit c of byte i: weight i of chunk c), then 128 bytes of nibbles (chunk 2k the low ones of bytes 32k ...).
static inline void gb_w_q5_k(GbPtr r, int c, thread float *w) {
    GbPtr b = r + 176 * (c / 8);
    int j = c % 8;
    float d = gb_half(b), dm = gb_half(b + 2);
    GbPtr s = b + 4;
    int sc, m;
    if (j < 4) {
        sc = int(s[j]) & 63;
        m = int(s[j + 4]) & 63;
    } else {
        sc = (int(s[j + 4]) & 15) | ((int(s[j - 4]) >> 6) << 4);
        m = (int(s[j + 4]) >> 4) | ((int(s[j]) >> 6) << 4);
    }
    float a = d * float(sc), z = -dm * float(m);
    GbPtr qh = b + 16, q = b + 48 + 32 * (j / 2);
    int sh = 4 * (j % 2);
    for (int i = 0; i < 32; i++) {
        int v = ((int(q[i]) >> sh) & 15) + 16 * ((int(qh[i]) >> j) & 1);
        w[i] = fma(a, float(v), z);
    }
}

// Q4_K, 144 bytes: d and dmin, the scales and mins as Q5_K's, then the nibbles. For the experts (experts.h): gemvk.h and
// gemmf.h have the products of whole matrices.
static inline void gb_w_q4_k(GbPtr r, int c, thread float *w) {
    GbPtr b = r + 144 * (c / 8);
    int j = c % 8;
    float d = gb_half(b), dm = gb_half(b + 2);
    GbPtr s = b + 4;
    int sc, m;
    if (j < 4) {
        sc = int(s[j]) & 63;
        m = int(s[j + 4]) & 63;
    } else {
        sc = (int(s[j + 4]) & 15) | ((int(s[j - 4]) >> 6) << 4);
        m = (int(s[j + 4]) >> 4) | ((int(s[j]) >> 6) << 4);
    }
    float a = d * float(sc), z = -dm * float(m);
    GbPtr q = b + 16 + 32 * (j / 2);
    int sh = 4 * (j % 2);
    for (int i = 0; i < 32; i++) w[i] = fma(a, float((int(q[i]) >> sh) & 15), z);
}

// Q6_K, 210 bytes: 128 bytes of nibbles, 64 of the 2 bits above them, 16 signed scales of 16 weights, d; less 32. Chunk c of a
// block is 32 nibbles and bits 2 (c % 4) of the 32 bytes of half c / 4. For the experts, as Q4_K's.
static inline void gb_w_q6_k(GbPtr r, int c, thread float *w) {
    GbPtr b = r + 210 * (c / 8);
    int j = c % 8;
    float d = gb_half(b + 208);
    device const char *s = (device const char *)(b + 192 + 2 * j);
    GbPtr ql = b + 64 * (j / 4) + 32 * (j % 2), qh = b + 128 + 32 * (j / 4);
    int sh = 4 * ((j % 4) / 2), hs = 2 * (j % 4);
    float a[2];
    for (int k = 0; k < 2; k++) a[k] = d * float(s[k]);
    for (int i = 0; i < 32; i++) w[i] = a[i / 16] * float((((int(ql[i]) >> sh) & 15) | (((int(qh[i]) >> hs) & 3) << 4)) - 32);
}

// Q3_K, 110 bytes: 32 bytes of third bits, 64 of 2-bit parts, 12 of 6-bit scales of 16 sub-blocks of 16, d. Chunk c of a
// block is the 2-bit parts at bits 2 (c % 4) of the 32 bytes of half c / 4, and bit c of the third bits.
static inline void gb_w_q3_k(GbPtr r, int c, thread float *w) {
    GbPtr b = r + 110 * (c / 8);
    int j = c % 8;
    float d = gb_half(b + 108);
    GbPtr s = b + 96, q = b + 32 + 32 * (j / 4);
    float a[2];
    for (int k = 0; k < 2; k++) {
        int l = 2 * j + k;
        int lo = l < 8 ? int(s[l]) & 15 : int(s[l - 8]) >> 4;
        int hi = (int(s[8 + l % 4]) >> (2 * (l / 4))) & 3;
        a[k] = d * float((lo | (hi << 4)) - 32);
    }
    int sh = 2 * (j % 4);
    for (int i = 0; i < 32; i++) {
        int v = ((int(q[i]) >> sh) & 3) - (((int(b[i]) >> j) & 1) != 0 ? 0 : 4);
        w[i] = a[i / 16] * float(v);
    }
}

// Q2_K, 84 bytes: 16 bytes of a 4-bit scale and a 4-bit min of each sub-block of 16, 64 of 2-bit weights (placed as
// Q3_K's), d and dmin.
static inline void gb_w_q2_k(GbPtr r, int c, thread float *w) {
    GbPtr b = r + 84 * (c / 8);
    int j = c % 8;
    float d = gb_half(b + 80), dm = gb_half(b + 82);
    GbPtr q = b + 16 + 32 * (j / 4);
    int sh = 2 * (j % 4);
    for (int i = 0; i < 32; i++) {
        int s = int(b[2 * j + i / 16]);
        w[i] = fma(d * float(s & 15), float((int(q[i]) >> sh) & 3), -dm * float(s >> 4));
    }
}

// `T` tokens a thread from token `T * (i / rows)`. `x` is token-major, `cols` numbers a token, `f32` or halves (`xh`); `out`
// token-major, `ostride` numbers a token; a tile's tokens past `ntok` are not read or written.
#define GEMMB(FMT, T)                                                                                                   \
kernel void gemmb_##FMT##_t##T(                                                                                         \
    device const uchar *w [[buffer(0)]],                                                                                \
    device const float *x [[buffer(1)]],                                                                                \
    device const float *res [[buffer(2)]],                                                                              \
    device float *out [[buffer(3)]],                                                                                    \
    constant int &rows [[buffer(4)]],                                                                                   \
    constant int &cols [[buffer(5)]],                                                                                   \
    constant int &rbytes [[buffer(6)]],                                                                                 \
    constant int &ntok [[buffer(7)]],                                                                                   \
    constant int &ostride [[buffer(8)]],                                                                                \
    constant int &at [[buffer(9)]],                                                                                     \
    constant int &has_res [[buffer(10)]],                                                                               \
    constant int &xh [[buffer(11)]],                                                                                    \
    uint i [[thread_position_in_grid]])                                                                                 \
{                                                                                                                       \
    int row = int(i) % rows, t0 = int(i) / rows * T;                                                                    \
    int nt = min(T, ntok - t0);                                                                                         \
    if (nt <= 0) return;                                                                                                \
    GbPtr r = w + (ulong)row * (ulong)rbytes;                                                                           \
    device const half *xf = (device const half *)x;                                                                     \
    float s[T];                                                                                                         \
    for (int t = 0; t < T; t++) s[t] = 0.0f;                                                                            \
    for (int c = 0; c < cols / 32; c++) {                                                                               \
        float v[32];                                                                                                    \
        gb_w_##FMT(r, c, v);                                                                                            \
        for (int t = 0; t < nt; t++) {                                                                                  \
            int p = (t0 + t) * cols + 32 * c;                                                                           \
            float a = s[t];                                                                                             \
            if (xh != 0) {                                                                                              \
                for (int k = 0; k < 32; k++) a = fma(v[k], float(xf[p + k]), a);                                        \
            } else {                                                                                                    \
                for (int k = 0; k < 32; k++) a = fma(v[k], x[p + k], a);                                                \
            }                                                                                                           \
            s[t] = a;                                                                                                   \
        }                                                                                                               \
    }                                                                                                                   \
    float b = has_res != 0 ? res[at + row] : 0.0f;                                                                      \
    for (int t = 0; t < nt; t++) out[(t0 + t) * ostride + at + row] = b + s[t];                                         \
}

#define GEMMB2(FMT) GEMMB(FMT, 1) GEMMB(FMT, 8)
GEMMB2(f32)
GEMMB2(f16)
GEMMB2(bf16)
GEMMB2(q8_0)
GEMMB2(q4_0)
GEMMB2(q4_1)
GEMMB2(q5_0)
GEMMB2(q5_1)
GEMMB2(mxfp4)
GEMMB2(q5_k)
GEMMB2(q3_k)
GEMMB2(q2_k)
