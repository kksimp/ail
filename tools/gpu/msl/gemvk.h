// Float products of GGUF K-quant matrices by one vector (std.gpu, float mode): `out[row] = res[row] + sum_c w[row][c] * x[c]`
// with the weights of Q4_K or Q6_K super-blocks dequantised in registers and the products added with fused multiply-adds, the
// way the float mode of std.gpu.52 does for MLX 4-bit. The sums are in the GPU's order (no bit promise; the CPU reference
// agrees to rounding).
//
// Q4_K block (144 bytes, 256 weights): d and dmin (halves), 12 bytes of 6-bit scales and mins of 8 sub-blocks of 32 (ggml's
// packing), 128 bytes where chunk c (32 bytes) holds sub-block 2c in its low nibbles and 2c + 1 in its high ones. Weight =
// d * sc[j] * nibble - dmin * m[j].
// Q6_K block (210 bytes): ql (128), qh (64), 16 i8 scales, d. In half n (128 weights), for l < 32 and is = l / 16:
// w[128n + l + 32k] = d * sc[8n + is + 2k] * (q - 32), the 6-bit q of k = 0..3 the low/high nibble of ql[64n + l] or
// ql[64n + l + 32] with bits 2k, 2k + 1 of qh[32n + l] on top.
//
// Work: a SIMD group of 32 lanes makes RPS rows. A block is 8 parts, one a lane: Q4_K part p = 16 bytes of qs (half h = p % 2
// of chunk c = p / 2: 16 weights of sub-block 2c and 16 of 2c + 1); Q6_K part p = 8 values of l (l0 = 8 * (p % 4)) of half
// n = p / 4 (32 weights, 4 scales). 4 blocks a round; the lane reads its part's activations once for the RPS rows and the
// weights of every row before multiplying. XH 1 reads half-precision activations. Then `simd_sum`.
#ifndef GEMVK_H
#define GEMVK_H
#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define GK_DEV device
#define GK_THREAD thread
#define GK_I8 char
#else
#define GK_DEV
#define GK_THREAD
#define GK_I8 signed char
#endif

static inline float gk_half(ushort h) { return float(as_type<half>(h)); }

// The 6-bit scale and min of sub-block j of a Q4_K block from its 12 scale bytes `q` (ggml's get_scale_min_k4).
static inline void gk_scale_min(GK_THREAD const uchar *q, int j, GK_THREAD float &sc, GK_THREAD float &m) {
    if (j < 4) {
        sc = float(q[j] & 63);
        m = float(q[j + 4] & 63);
    } else {
        sc = float((q[j + 4] & 0xF) | ((q[j - 4] >> 6) << 4));
        m = float((q[j + 4] >> 4) | ((q[j] >> 6) << 4));
    }
}

// Activations `n` from `at` as floats (f32 or half buffer).
static inline void gk_acts(GK_DEV const void *x, int at, int n, int xh, GK_THREAD float *dst) {
    if (xh) {
        GK_DEV const half *p = (GK_DEV const half *)x + at;
        for (int i = 0; i < n; i++) dst[i] = float(p[i]);
    } else {
        GK_DEV const float *p = (GK_DEV const float *)x + at;
        for (int i = 0; i < n; i++) dst[i] = p[i];
    }
}

// One lane's partial sums of a Q4_K product (RPS rows from row0; a row past `rows` repeats the last and is not stored).
#define GK4_LANE(RPS)                                                                                                   \
static inline void gk4_lane_##RPS(GK_DEV const uchar *w, GK_DEV const void *x, int xh, int rows, int nb, int row0,     \
                                  int lane, GK_THREAD float *part) {                                                    \
    for (int r = 0; r < RPS; r++) part[r] = 0.0f;                                                                       \
    for (int u = lane; u < nb * 8; u += 32) {                                                                           \
        int blk = u / 8, p = u % 8, c = p / 2, h = p % 2;                                                               \
        uint hd[RPS][4];                                                                                                \
        uint qv[RPS][4];                                                                                                \
        for (int r = 0; r < RPS; r++) {                                                                                 \
            int row = row0 + r < rows ? row0 + r : rows - 1;                                                            \
            GK_DEV const uint *bp = (GK_DEV const uint *)(w + (ulong)row * (ulong)(nb * 144) + (ulong)blk * 144ul);    \
            for (int k = 0; k < 4; k++) hd[r][k] = bp[k];                                                               \
            for (int k = 0; k < 4; k++) qv[r][k] = bp[4 + 8 * c + 4 * h + k];                                           \
        }                                                                                                               \
        float xl[16], xhh[16];                                                                                          \
        gk_acts(x, blk * 256 + 64 * c + 16 * h, 16, xh, xl);                                                           \
        gk_acts(x, blk * 256 + 64 * c + 32 + 16 * h, 16, xh, xhh);                                                     \
        float sl = 0.0f, sh = 0.0f;                                                                                     \
        for (int i = 0; i < 16; i++) { sl += xl[i]; sh += xhh[i]; }                                                     \
        for (int r = 0; r < RPS; r++) {                                                                                 \
            float dl = 0.0f, dh = 0.0f;                                                                                 \
            for (int k = 0; k < 4; k++) {                                                                               \
                uint v = qv[r][k];                                                                                      \
                for (int b = 0; b < 4; b++) {                                                                           \
                    dl = fma(float((v >> (8 * b)) & 15u), xl[4 * k + b], dl);                                           \
                    dh = fma(float((v >> (8 * b + 4)) & 15u), xhh[4 * k + b], dh);                                      \
                }                                                                                                       \
            }                                                                                                           \
            uchar q[12];                                                                                                \
            for (int k = 0; k < 12; k++) q[k] = uchar(hd[r][1 + k / 4] >> (8 * (k % 4)));                               \
            float s0, m0, s1, m1;                                                                                       \
            gk_scale_min(q, 2 * c, s0, m0);                                                                             \
            gk_scale_min(q, 2 * c + 1, s1, m1);                                                                         \
            float d = gk_half(ushort(hd[r][0] & 0xFFFFu)), dm = gk_half(ushort(hd[r][0] >> 16));                        \
            part[r] = fma(d, fma(s0, dl, s1 * dh), fma(-dm, fma(m0, sl, m1 * sh), part[r]));                           \
        }                                                                                                               \
    }                                                                                                                   \
}

// The Q4_K lane again with the scales taken from the header words by shifts (no byte array indexed by the chunk, which can
// land in memory) and the nibbles masked in place in 16-bit words against activations scaled by 1, 1/16, 1/256 and 1/4096
// once for all RPS rows (powers of two: exact), so a weight costs an and, a convert and an FMA.
#define GK4B_LANE(RPS)                                                                                                  \
static inline void gk4b_lane_##RPS(GK_DEV const uchar *w, GK_DEV const void *x, int xh, int rows, int nb, int row0,    \
                                   int lane, GK_THREAD float *part) {                                                   \
    for (int r = 0; r < RPS; r++) part[r] = 0.0f;                                                                       \
    for (int u = lane; u < nb * 8; u += 32) {                                                                           \
        int blk = u / 8, p = u % 8, c = p / 2, h = p % 2;                                                               \
        float xl[16], xhh[16];                                                                                          \
        gk_acts(x, blk * 256 + 64 * c + 16 * h, 16, xh, xl);                                                           \
        gk_acts(x, blk * 256 + 64 * c + 32 + 16 * h, 16, xh, xhh);                                                     \
        float sl = 0.0f, sh = 0.0f;                                                                                     \
        float ya[8], yb[8], yc[8], yd[8];                                                                               \
        for (int i = 0; i < 8; i++) {                                                                                   \
            sl += xl[2 * i] + xl[2 * i + 1];                                                                            \
            sh += xhh[2 * i] + xhh[2 * i + 1];                                                                          \
            ya[i] = xl[2 * i];                                                                                          \
            yb[i] = xl[2 * i + 1] * (1.0f / 256.0f);                                                                    \
            yc[i] = xhh[2 * i] * (1.0f / 16.0f);                                                                        \
            yd[i] = xhh[2 * i + 1] * (1.0f / 4096.0f);                                                                  \
        }                                                                                                               \
        int j0 = 2 * c, k0 = (j0 & 3) * 8, k1 = k0 + 8;                                                                 \
        for (int r = 0; r < RPS; r++) {                                                                                 \
            int row = row0 + r < rows ? row0 + r : rows - 1;                                                            \
            GK_DEV const uint *bp = (GK_DEV const uint *)(w + (ulong)row * (ulong)(nb * 144) + (ulong)blk * 144ul);    \
            uint h0 = bp[0], h1 = bp[1], h2 = bp[2], h3 = bp[3];                                                        \
            GK_DEV const ushort *qs = (GK_DEV const ushort *)(bp + 4 + 8 * c + 4 * h);                                 \
            float dl = 0.0f, dh = 0.0f;                                                                                 \
            for (int i = 0; i < 8; i++) {                                                                               \
                ushort v = qs[i];                                                                                       \
                dl = fma(float(v & 0x000Fu), ya[i], dl);                                                                \
                dh = fma(float(v & 0x00F0u), yc[i], dh);                                                                \
                dl = fma(float(v & 0x0F00u), yb[i], dl);                                                                \
                dh = fma(float(v & 0xF000u), yd[i], dh);                                                                \
            }                                                                                                           \
            uint s0, m0, s1, m1;                                                                                        \
            if (c < 2) {                                                                                                \
                s0 = (h1 >> k0) & 63u; m0 = (h2 >> k0) & 63u;                                                           \
                s1 = (h1 >> k1) & 63u; m1 = (h2 >> k1) & 63u;                                                           \
            } else {                                                                                                    \
                s0 = ((h3 >> k0) & 15u) | (((h1 >> (k0 + 6)) & 3u) << 4);                                               \
                m0 = ((h3 >> (k0 + 4)) & 15u) | (((h2 >> (k0 + 6)) & 3u) << 4);                                         \
                s1 = ((h3 >> k1) & 15u) | (((h1 >> (k1 + 6)) & 3u) << 4);                                               \
                m1 = ((h3 >> (k1 + 4)) & 15u) | (((h2 >> (k1 + 6)) & 3u) << 4);                                         \
            }                                                                                                           \
            float d = gk_half(ushort(h0 & 0xFFFFu)), dm = gk_half(ushort(h0 >> 16));                                    \
            part[r] = fma(d, fma(float(s0), dl, float(s1) * dh),                                                        \
                          fma(-dm, fma(float(m0), sl, float(m1) * sh), part[r]));                                       \
        }                                                                                                               \
    }                                                                                                                   \
}

// The Q4_K lane with Q bytes of qs a part (8, 16 or 32: 128 / Q parts a block), the rest as in GK4B_LANE (Q 16).
#define GK4Q_LANE(RPS, Q)                                                                                               \
static inline void gk4q##Q##_lane_##RPS(GK_DEV const uchar *w, GK_DEV const void *x, int xh, int rows, int nb,          \
                                         int row0, int lane, GK_THREAD float *part) {                                   \
    for (int r = 0; r < RPS; r++) part[r] = 0.0f;                                                                       \
    for (int u = lane; u < nb * (128 / Q); u += 32) {                                                                   \
        int blk = u / (128 / Q), q0 = (u % (128 / Q)) * Q, c = q0 / 32, o = q0 % 32;                                    \
        float xl[Q], xhh[Q];                                                                                            \
        gk_acts(x, blk * 256 + 64 * c + o, Q, xh, xl);                                                                  \
        gk_acts(x, blk * 256 + 64 * c + 32 + o, Q, xh, xhh);                                                            \
        float sl = 0.0f, sh = 0.0f;                                                                                     \
        float ya[Q / 2], yb[Q / 2], yc[Q / 2], yd[Q / 2];                                                               \
        for (int i = 0; i < Q / 2; i++) {                                                                               \
            sl += xl[2 * i] + xl[2 * i + 1];                                                                            \
            sh += xhh[2 * i] + xhh[2 * i + 1];                                                                          \
            ya[i] = xl[2 * i];                                                                                          \
            yb[i] = xl[2 * i + 1] * (1.0f / 256.0f);                                                                    \
            yc[i] = xhh[2 * i] * (1.0f / 16.0f);                                                                        \
            yd[i] = xhh[2 * i + 1] * (1.0f / 4096.0f);                                                                  \
        }                                                                                                               \
        int j0 = 2 * c, k0 = (j0 & 3) * 8, k1 = k0 + 8;                                                                 \
        for (int r = 0; r < RPS; r++) {                                                                                 \
            int row = row0 + r < rows ? row0 + r : rows - 1;                                                            \
            GK_DEV const uint *bp = (GK_DEV const uint *)(w + (ulong)row * (ulong)(nb * 144) + (ulong)blk * 144ul);     \
            uint h0 = bp[0], h1 = bp[1], h2 = bp[2], h3 = bp[3];                                                        \
            GK_DEV const ushort *qs = (GK_DEV const ushort *)((GK_DEV const uchar *)bp + 16 + q0);                      \
            float dl = 0.0f, dh = 0.0f;                                                                                 \
            for (int i = 0; i < Q / 2; i++) {                                                                           \
                ushort v = qs[i];                                                                                       \
                dl = fma(float(v & 0x000Fu), ya[i], dl);                                                                \
                dh = fma(float(v & 0x00F0u), yc[i], dh);                                                                \
                dl = fma(float(v & 0x0F00u), yb[i], dl);                                                                \
                dh = fma(float(v & 0xF000u), yd[i], dh);                                                                \
            }                                                                                                           \
            uint s0, m0, s1, m1;                                                                                        \
            if (c < 2) {                                                                                                \
                s0 = (h1 >> k0) & 63u; m0 = (h2 >> k0) & 63u;                                                           \
                s1 = (h1 >> k1) & 63u; m1 = (h2 >> k1) & 63u;                                                           \
            } else {                                                                                                    \
                s0 = ((h3 >> k0) & 15u) | (((h1 >> (k0 + 6)) & 3u) << 4);                                               \
                m0 = ((h3 >> (k0 + 4)) & 15u) | (((h2 >> (k0 + 6)) & 3u) << 4);                                         \
                s1 = ((h3 >> k1) & 15u) | (((h1 >> (k1 + 6)) & 3u) << 4);                                               \
                m1 = ((h3 >> (k1 + 4)) & 15u) | (((h2 >> (k1 + 6)) & 3u) << 4);                                         \
            }                                                                                                           \
            float d = gk_half(ushort(h0 & 0xFFFFu)), dm = gk_half(ushort(h0 >> 16));                                    \
            part[r] = fma(d, fma(float(s0), dl, float(s1) * dh),                                                        \
                          fma(-dm, fma(float(m0), sl, float(m1) * sh), part[r]));                                       \
        }                                                                                                               \
    }                                                                                                                   \
}

// One lane's partial sums of a Q6_K product.
#define GK6_LANE(RPS)                                                                                                   \
static inline void gk6_lane_##RPS(GK_DEV const uchar *w, GK_DEV const void *x, int xh, int rows, int nb, int row0,     \
                                  int lane, GK_THREAD float *part) {                                                    \
    for (int r = 0; r < RPS; r++) part[r] = 0.0f;                                                                       \
    for (int u = lane; u < nb * 8; u += 32) {                                                                           \
        int blk = u / 8, p = u % 8, n = p / 4, l0 = 8 * (p % 4), is = l0 / 16;                                          \
        ushort qa[RPS][4], qb[RPS][4], qhv[RPS][4];                                                                     \
        float dsc[RPS][4];                                                                                              \
        for (int r = 0; r < RPS; r++) {                                                                                 \
            int row = row0 + r < rows ? row0 + r : rows - 1;                                                            \
            GK_DEV const uchar *bp = w + (ulong)row * (ulong)(nb * 210) + (ulong)blk * 210ul;                          \
            GK_DEV const ushort *ql = (GK_DEV const ushort *)(bp + 64 * n + l0);                                        \
            GK_DEV const ushort *qh = (GK_DEV const ushort *)(bp + 128 + 32 * n + l0);                                  \
            for (int k = 0; k < 4; k++) { qa[r][k] = ql[k]; qb[r][k] = ql[16 + k]; qhv[r][k] = qh[k]; }                 \
            float d = gk_half(((GK_DEV const ushort *)(bp + 208))[0]);                                                  \
            GK_DEV const GK_I8 *sc = (GK_DEV const GK_I8 *)(bp + 192 + 8 * n + is);                                       \
            for (int k = 0; k < 4; k++) dsc[r][k] = d * float(sc[2 * k]);                                               \
        }                                                                                                               \
        float xa[4][8];                                                                                                 \
        float xsum[4];                                                                                                  \
        for (int k = 0; k < 4; k++) {                                                                                   \
            gk_acts(x, blk * 256 + 128 * n + l0 + 32 * k, 8, xh, xa[k]);                                                \
            float t = 0.0f;                                                                                             \
            for (int i = 0; i < 8; i++) t += xa[k][i];                                                                  \
            xsum[k] = t;                                                                                                \
        }                                                                                                               \
        for (int r = 0; r < RPS; r++) {                                                                                 \
            float dk[4] = {0.0f, 0.0f, 0.0f, 0.0f};                                                                     \
            for (int i = 0; i < 8; i++) {                                                                               \
                uint a = (qa[r][i / 2] >> (8 * (i % 2))) & 255u;                                                        \
                uint b = (qb[r][i / 2] >> (8 * (i % 2))) & 255u;                                                        \
                uint hb = (qhv[r][i / 2] >> (8 * (i % 2))) & 255u;                                                      \
                dk[0] = fma(float((a & 15u) | ((hb & 3u) << 4)), xa[0][i], dk[0]);                                      \
                dk[1] = fma(float((b & 15u) | (((hb >> 2) & 3u) << 4)), xa[1][i], dk[1]);                               \
                dk[2] = fma(float((a >> 4) | (((hb >> 4) & 3u) << 4)), xa[2][i], dk[2]);                                \
                dk[3] = fma(float((b >> 4) | (((hb >> 6) & 3u) << 4)), xa[3][i], dk[3]);                                \
            }                                                                                                           \
            float t = part[r];                                                                                          \
            for (int k = 0; k < 4; k++) t = fma(dsc[r][k], fma(-32.0f, xsum[k], dk[k]), t);                            \
            part[r] = t;                                                                                                \
        }                                                                                                               \
    }                                                                                                                   \
}

// The Q6_K lane again with the 4-bit and 2-bit parts masked in place in 16-bit words (no shifts or ors) against activations
// scaled once for all RPS rows by the powers of two that undo each mask's position (exact): a weight costs two ands, two
// converts and two FMAs.
#define GK6B_LANE(RPS)                                                                                                  \
static inline void gk6b_lane_##RPS(GK_DEV const uchar *w, GK_DEV const void *x, int xh, int rows, int nb, int row0,    \
                                   int lane, GK_THREAD float *part) {                                                   \
    for (int r = 0; r < RPS; r++) part[r] = 0.0f;                                                                       \
    for (int u = lane; u < nb * 8; u += 32) {                                                                           \
        int blk = u / 8, p = u % 8, n = p / 4, l0 = 8 * (p % 4), is = l0 / 16;                                          \
        float xn[4][8], xq[4][8], xsum[4];                                                                              \
        for (int k = 0; k < 4; k++) {                                                                                   \
            float xa[8];                                                                                                \
            gk_acts(x, blk * 256 + 128 * n + l0 + 32 * k, 8, xh, xa);                                                  \
            float t = 0.0f;                                                                                             \
            float nf = k < 2 ? 1.0f : 1.0f / 16.0f;                                                                     \
            float qf = k == 0 ? 16.0f : k == 1 ? 4.0f : k == 2 ? 1.0f : 0.25f;                                          \
            for (int i = 0; i < 8; i++) {                                                                               \
                t += xa[i];                                                                                             \
                float o = i % 2 == 0 ? 1.0f : 1.0f / 256.0f;                                                            \
                xn[k][i] = xa[i] * (nf * o);                                                                            \
                xq[k][i] = xa[i] * (qf * o);                                                                            \
            }                                                                                                           \
            xsum[k] = t;                                                                                                \
        }                                                                                                               \
        for (int r = 0; r < RPS; r++) {                                                                                 \
            int row = row0 + r < rows ? row0 + r : rows - 1;                                                            \
            GK_DEV const uchar *bp = w + (ulong)row * (ulong)(nb * 210) + (ulong)blk * 210ul;                          \
            GK_DEV const ushort *ql = (GK_DEV const ushort *)(bp + 64 * n + l0);                                        \
            GK_DEV const ushort *qh = (GK_DEV const ushort *)(bp + 128 + 32 * n + l0);                                  \
            float d = gk_half(((GK_DEV const ushort *)(bp + 208))[0]);                                                  \
            GK_DEV const GK_I8 *sc = (GK_DEV const GK_I8 *)(bp + 192 + 8 * n + is);                                       \
            float dk[4] = {0.0f, 0.0f, 0.0f, 0.0f};                                                                     \
            for (int i2 = 0; i2 < 4; i2++) {                                                                            \
                ushort a = ql[i2], b = ql[16 + i2], hb = qh[i2];                                                        \
                int e = 2 * i2, o = 2 * i2 + 1;                                                                         \
                dk[0] = fma(float(a & 0x000Fu), xn[0][e], dk[0]);                                                       \
                dk[0] = fma(float(a & 0x0F00u), xn[0][o], dk[0]);                                                       \
                dk[0] = fma(float(hb & 0x0003u), xq[0][e], dk[0]);                                                      \
                dk[0] = fma(float(hb & 0x0300u), xq[0][o], dk[0]);                                                      \
                dk[1] = fma(float(b & 0x000Fu), xn[1][e], dk[1]);                                                       \
                dk[1] = fma(float(b & 0x0F00u), xn[1][o], dk[1]);                                                       \
                dk[1] = fma(float(hb & 0x000Cu), xq[1][e], dk[1]);                                                      \
                dk[1] = fma(float(hb & 0x0C00u), xq[1][o], dk[1]);                                                      \
                dk[2] = fma(float(a & 0x00F0u), xn[2][e], dk[2]);                                                       \
                dk[2] = fma(float(a & 0xF000u), xn[2][o], dk[2]);                                                       \
                dk[2] = fma(float(hb & 0x0030u), xq[2][e], dk[2]);                                                      \
                dk[2] = fma(float(hb & 0x3000u), xq[2][o], dk[2]);                                                      \
                dk[3] = fma(float(b & 0x00F0u), xn[3][e], dk[3]);                                                       \
                dk[3] = fma(float(b & 0xF000u), xn[3][o], dk[3]);                                                       \
                dk[3] = fma(float(hb & 0x00C0u), xq[3][e], dk[3]);                                                      \
                dk[3] = fma(float(hb & 0xC000u), xq[3][o], dk[3]);                                                      \
            }                                                                                                           \
            float t = part[r];                                                                                          \
            for (int k = 0; k < 4; k++) t = fma(d * float(sc[2 * k]), fma(-32.0f, xsum[k], dk[k]), t);                 \
            part[r] = t;                                                                                                \
        }                                                                                                               \
    }                                                                                                                   \
}

// GK4Q_LANE and GK6B_LANE with the parts a lane takes every `stride`-th (the stream form, GEMVKS).
#define GK4QS_LANE(RPS, Q)                                                                                               \
static inline void gk4qs##Q##_lane_##RPS(GK_DEV const uchar *w, GK_DEV const void *x, int xh, int rows, int nb,          \
                                         int row0, int lane, int stride, GK_THREAD float *part) {                                   \
    for (int r = 0; r < RPS; r++) part[r] = 0.0f;                                                                       \
    for (int u = lane; u < nb * (128 / Q); u += stride) {                                                                   \
        int blk = u / (128 / Q), q0 = (u % (128 / Q)) * Q, c = q0 / 32, o = q0 % 32;                                    \
        float xl[Q], xhh[Q];                                                                                            \
        gk_acts(x, blk * 256 + 64 * c + o, Q, xh, xl);                                                                  \
        gk_acts(x, blk * 256 + 64 * c + 32 + o, Q, xh, xhh);                                                            \
        float sl = 0.0f, sh = 0.0f;                                                                                     \
        float ya[Q / 2], yb[Q / 2], yc[Q / 2], yd[Q / 2];                                                               \
        for (int i = 0; i < Q / 2; i++) {                                                                               \
            sl += xl[2 * i] + xl[2 * i + 1];                                                                            \
            sh += xhh[2 * i] + xhh[2 * i + 1];                                                                          \
            ya[i] = xl[2 * i];                                                                                          \
            yb[i] = xl[2 * i + 1] * (1.0f / 256.0f);                                                                    \
            yc[i] = xhh[2 * i] * (1.0f / 16.0f);                                                                        \
            yd[i] = xhh[2 * i + 1] * (1.0f / 4096.0f);                                                                  \
        }                                                                                                               \
        int j0 = 2 * c, k0 = (j0 & 3) * 8, k1 = k0 + 8;                                                                 \
        for (int r = 0; r < RPS; r++) {                                                                                 \
            int row = row0 + r < rows ? row0 + r : rows - 1;                                                            \
            GK_DEV const uint *bp = (GK_DEV const uint *)(w + (ulong)row * (ulong)(nb * 144) + (ulong)blk * 144ul);     \
            uint h0 = bp[0], h1 = bp[1], h2 = bp[2], h3 = bp[3];                                                        \
            GK_DEV const ushort *qs = (GK_DEV const ushort *)((GK_DEV const uchar *)bp + 16 + q0);                      \
            float dl = 0.0f, dh = 0.0f;                                                                                 \
            for (int i = 0; i < Q / 2; i++) {                                                                           \
                ushort v = qs[i];                                                                                       \
                dl = fma(float(v & 0x000Fu), ya[i], dl);                                                                \
                dh = fma(float(v & 0x00F0u), yc[i], dh);                                                                \
                dl = fma(float(v & 0x0F00u), yb[i], dl);                                                                \
                dh = fma(float(v & 0xF000u), yd[i], dh);                                                                \
            }                                                                                                           \
            uint s0, m0, s1, m1;                                                                                        \
            if (c < 2) {                                                                                                \
                s0 = (h1 >> k0) & 63u; m0 = (h2 >> k0) & 63u;                                                           \
                s1 = (h1 >> k1) & 63u; m1 = (h2 >> k1) & 63u;                                                           \
            } else {                                                                                                    \
                s0 = ((h3 >> k0) & 15u) | (((h1 >> (k0 + 6)) & 3u) << 4);                                               \
                m0 = ((h3 >> (k0 + 4)) & 15u) | (((h2 >> (k0 + 6)) & 3u) << 4);                                         \
                s1 = ((h3 >> k1) & 15u) | (((h1 >> (k1 + 6)) & 3u) << 4);                                               \
                m1 = ((h3 >> (k1 + 4)) & 15u) | (((h2 >> (k1 + 6)) & 3u) << 4);                                         \
            }                                                                                                           \
            float d = gk_half(ushort(h0 & 0xFFFFu)), dm = gk_half(ushort(h0 >> 16));                                    \
            part[r] = fma(d, fma(float(s0), dl, float(s1) * dh),                                                        \
                          fma(-dm, fma(float(m0), sl, float(m1) * sh), part[r]));                                       \
        }                                                                                                               \
    }                                                                                                                   \
}

#define GK6BS_LANE(RPS)                                                                                                  \
static inline void gk6bs_lane_##RPS(GK_DEV const uchar *w, GK_DEV const void *x, int xh, int rows, int nb, int row0,    \
                                   int lane, int stride, GK_THREAD float *part) {                                                   \
    for (int r = 0; r < RPS; r++) part[r] = 0.0f;                                                                       \
    for (int u = lane; u < nb * 8; u += stride) {                                                                           \
        int blk = u / 8, p = u % 8, n = p / 4, l0 = 8 * (p % 4), is = l0 / 16;                                          \
        float xn[4][8], xq[4][8], xsum[4];                                                                              \
        for (int k = 0; k < 4; k++) {                                                                                   \
            float xa[8];                                                                                                \
            gk_acts(x, blk * 256 + 128 * n + l0 + 32 * k, 8, xh, xa);                                                  \
            float t = 0.0f;                                                                                             \
            float nf = k < 2 ? 1.0f : 1.0f / 16.0f;                                                                     \
            float qf = k == 0 ? 16.0f : k == 1 ? 4.0f : k == 2 ? 1.0f : 0.25f;                                          \
            for (int i = 0; i < 8; i++) {                                                                               \
                t += xa[i];                                                                                             \
                float o = i % 2 == 0 ? 1.0f : 1.0f / 256.0f;                                                            \
                xn[k][i] = xa[i] * (nf * o);                                                                            \
                xq[k][i] = xa[i] * (qf * o);                                                                            \
            }                                                                                                           \
            xsum[k] = t;                                                                                                \
        }                                                                                                               \
        for (int r = 0; r < RPS; r++) {                                                                                 \
            int row = row0 + r < rows ? row0 + r : rows - 1;                                                            \
            GK_DEV const uchar *bp = w + (ulong)row * (ulong)(nb * 210) + (ulong)blk * 210ul;                          \
            GK_DEV const ushort *ql = (GK_DEV const ushort *)(bp + 64 * n + l0);                                        \
            GK_DEV const ushort *qh = (GK_DEV const ushort *)(bp + 128 + 32 * n + l0);                                  \
            float d = gk_half(((GK_DEV const ushort *)(bp + 208))[0]);                                                  \
            GK_DEV const GK_I8 *sc = (GK_DEV const GK_I8 *)(bp + 192 + 8 * n + is);                                       \
            float dk[4] = {0.0f, 0.0f, 0.0f, 0.0f};                                                                     \
            for (int i2 = 0; i2 < 4; i2++) {                                                                            \
                ushort a = ql[i2], b = ql[16 + i2], hb = qh[i2];                                                        \
                int e = 2 * i2, o = 2 * i2 + 1;                                                                         \
                dk[0] = fma(float(a & 0x000Fu), xn[0][e], dk[0]);                                                       \
                dk[0] = fma(float(a & 0x0F00u), xn[0][o], dk[0]);                                                       \
                dk[0] = fma(float(hb & 0x0003u), xq[0][e], dk[0]);                                                      \
                dk[0] = fma(float(hb & 0x0300u), xq[0][o], dk[0]);                                                      \
                dk[1] = fma(float(b & 0x000Fu), xn[1][e], dk[1]);                                                       \
                dk[1] = fma(float(b & 0x0F00u), xn[1][o], dk[1]);                                                       \
                dk[1] = fma(float(hb & 0x000Cu), xq[1][e], dk[1]);                                                      \
                dk[1] = fma(float(hb & 0x0C00u), xq[1][o], dk[1]);                                                      \
                dk[2] = fma(float(a & 0x00F0u), xn[2][e], dk[2]);                                                       \
                dk[2] = fma(float(a & 0xF000u), xn[2][o], dk[2]);                                                       \
                dk[2] = fma(float(hb & 0x0030u), xq[2][e], dk[2]);                                                      \
                dk[2] = fma(float(hb & 0x3000u), xq[2][o], dk[2]);                                                      \
                dk[3] = fma(float(b & 0x00F0u), xn[3][e], dk[3]);                                                       \
                dk[3] = fma(float(b & 0xF000u), xn[3][o], dk[3]);                                                       \
                dk[3] = fma(float(hb & 0x00C0u), xq[3][e], dk[3]);                                                      \
                dk[3] = fma(float(hb & 0xC000u), xq[3][o], dk[3]);                                                      \
            }                                                                                                           \
            float t = part[r];                                                                                          \
            for (int k = 0; k < 4; k++) t = fma(d * float(sc[2 * k]), fma(-32.0f, xsum[k], dk[k]), t);                 \
            part[r] = t;                                                                                                \
        }                                                                                                               \
    }                                                                                                                   \
}


// A row's output: the sum `t` (`has_res` 0), `*res + t` (1), or `*res + k * t` with `has_res` the bits of the f32 `k` (a model
// that scales its residual branches, std.gpu.63; 1 is no such bits, it would be a subnormal number).
static inline float gk_res(int has_res, GK_DEV const float *res, float t)
{
    return has_res == 0 ? t : has_res == 1 ? *res + t : fma(as_type<float>(has_res), t, *res);
}

#ifdef __METAL_VERSION__
// Buffers: 0 weights (rows of nb blocks), 1 x (f32, or half with XH), 2 res, 3 out. Constants: 4 rows, 5 nb, 6 has_res,
// 7 obase (row r writes out[obase + r] and adds res[obase + r]: the parts of a stacked matrix in their own formats).
#define GEMVK(NAME, LANEFN, RPS, XH)                                                                                    \
kernel void NAME(                                                                                                       \
    device const uchar *w [[buffer(0)]],                                                                                \
    device const void *x [[buffer(1)]],                                                                                 \
    device const float *res [[buffer(2)]],                                                                              \
    device float *out [[buffer(3)]],                                                                                    \
    constant int &rows [[buffer(4)]],                                                                                   \
    constant int &nb [[buffer(5)]],                                                                                     \
    constant int &has_res [[buffer(6)]],                                                                                \
    constant int &obase [[buffer(7)]],                                                                                  \
    uint tg [[threadgroup_position_in_grid]],                                                                           \
    uint sg [[simdgroup_index_in_threadgroup]],                                                                         \
    uint nsg [[simdgroups_per_threadgroup]],                                                                            \
    uint lane [[thread_index_in_simdgroup]])                                                                            \
{                                                                                                                       \
    int row0 = (int(tg) * int(nsg) + int(sg)) * RPS;                                                                    \
    if (row0 >= rows) return;                                                                                           \
    float part[RPS];                                                                                                    \
    LANEFN(w, x, XH, rows, nb, row0, int(lane), part);                                                                  \
    for (int r = 0; r < RPS; r++) {                                                                                     \
        float t = simd_sum(part[r]);                                                                                    \
        int o = obase + row0 + r;                                                                                       \
        if (lane == 0u && row0 + r < rows) out[o] = gk_res(has_res, res + o, t);                                        \
    }                                                                                                                   \
}
// With GK_LANES_ONLY the library makes its own lanes and kernels from the macros (std/gpu/kquant.ail, the experts' kernels).
#ifndef GK_LANES_ONLY
GK4_LANE(1)
GK4_LANE(2)
GK4_LANE(4)
GK6_LANE(1)
GK6_LANE(2)
GK6_LANE(4)
GK4B_LANE(2)
GK4B_LANE(4)
GK4B_LANE(8)
GK6_LANE(8)
GEMVK(gemv_q4k_r1_x0, gk4_lane_1, 1, 0)
GEMVK(gemv_q4kb_r2_x0, gk4b_lane_2, 2, 0)
GEMVK(gemv_q4kb_r4_x0, gk4b_lane_4, 4, 0)
GEMVK(gemv_q4kb_r2_x1, gk4b_lane_2, 2, 1)
GEMVK(gemv_q4kb_r4_x1, gk4b_lane_4, 4, 1)
GEMVK(gemv_q4kb_r8_x1, gk4b_lane_8, 8, 1)
GEMVK(gemv_q6k_r8_x1, gk6_lane_8, 8, 1)
GK6B_LANE(1)
GK6B_LANE(2)
GK6B_LANE(4)
GEMVK(gemv_q6kb_r1_x0, gk6b_lane_1, 1, 0)
GEMVK(gemv_q6kb_r2_x0, gk6b_lane_2, 2, 0)
GEMVK(gemv_q6kb_r2_x1, gk6b_lane_2, 2, 1)
GEMVK(gemv_q6kb_r4_x1, gk6b_lane_4, 4, 1)
GEMVK(gemv_q4k_r2_x0, gk4_lane_2, 2, 0)
GEMVK(gemv_q4k_r4_x0, gk4_lane_4, 4, 0)
GEMVK(gemv_q4k_r2_x1, gk4_lane_2, 2, 1)
GEMVK(gemv_q4k_r4_x1, gk4_lane_4, 4, 1)
GEMVK(gemv_q6k_r1_x0, gk6_lane_1, 1, 0)
GEMVK(gemv_q6k_r2_x0, gk6_lane_2, 2, 0)
GEMVK(gemv_q6k_r4_x0, gk6_lane_4, 4, 0)
GEMVK(gemv_q6k_r2_x1, gk6_lane_2, 2, 1)
GEMVK(gemv_q6k_r4_x1, gk6_lane_4, 4, 1)
#endif
// Two formats in one dispatch: rows below `rows_a` from buffer 0 by LANEA, the rest from buffer 4 by LANEB (a stacked matrix
// whose last part is in another format, as a Q4_K_M q, k and v). Buffers 0-4, then constants 5 rows, 6 nb, 7 has_res, 8 obase,
// 9 rows_a (a multiple of RPS, so a SIMD group's rows are all of one part).
#define GEMVK2(NAME, LANEA, LANEB, RPS, XH)                                                                             \
kernel void NAME(                                                                                                       \
    device const uchar *w [[buffer(0)]],                                                                                \
    device const void *x [[buffer(1)]],                                                                                 \
    device const float *res [[buffer(2)]],                                                                              \
    device float *out [[buffer(3)]],                                                                                    \
    device const uchar *wb [[buffer(4)]],                                                                               \
    constant int &rows [[buffer(5)]],                                                                                   \
    constant int &nb [[buffer(6)]],                                                                                     \
    constant int &has_res [[buffer(7)]],                                                                                \
    constant int &obase [[buffer(8)]],                                                                                  \
    constant int &rows_a [[buffer(9)]],                                                                                 \
    uint tg [[threadgroup_position_in_grid]],                                                                           \
    uint sg [[simdgroup_index_in_threadgroup]],                                                                         \
    uint nsg [[simdgroups_per_threadgroup]],                                                                            \
    uint lane [[thread_index_in_simdgroup]])                                                                            \
{                                                                                                                       \
    int row0 = (int(tg) * int(nsg) + int(sg)) * RPS;                                                                    \
    if (row0 >= rows) return;                                                                                           \
    float part[RPS];                                                                                                    \
    if (row0 < rows_a) LANEA(w, x, XH, rows_a, nb, row0, int(lane), part);                                              \
    else LANEB(wb, x, XH, rows - rows_a, nb, row0 - rows_a, int(lane), part);                                           \
    for (int r = 0; r < RPS; r++) {                                                                                     \
        float t = simd_sum(part[r]);                                                                                    \
        int o = obase + row0 + r;                                                                                       \
        if (lane == 0u && row0 + r < rows) out[o] = gk_res(has_res, res + o, t);                                        \
    }                                                                                                                   \
}
// The stream form of the K-quant products (std.gpu.53, ADR 1461): the lanes above with a stride, so `KS` SIMD groups of a
// threadgroup split the same `RPS` rows (SIMD group k of a set takes parts k * 32 + lane, then every `32 * KS`-th) and add their
// sums in threadgroup memory: shorter runs a thread on long rows. Buffers and constants as GEMVK.
#define GEMVKS(NAME, LANEFN, RPS, XH, KS)                                                                               \
kernel void NAME(                                                                                                       \
    device const uchar *w [[buffer(0)]],                                                                                \
    device const void *x [[buffer(1)]],                                                                                 \
    device const float *res [[buffer(2)]],                                                                              \
    device float *out [[buffer(3)]],                                                                                    \
    constant int &rows [[buffer(4)]],                                                                                   \
    constant int &nb [[buffer(5)]],                                                                                     \
    constant int &has_res [[buffer(6)]],                                                                                \
    constant int &obase [[buffer(7)]],                                                                                  \
    uint tg [[threadgroup_position_in_grid]],                                                                           \
    uint sg [[simdgroup_index_in_threadgroup]],                                                                         \
    uint nsg [[simdgroups_per_threadgroup]],                                                                            \
    uint lane [[thread_index_in_simdgroup]])                                                                            \
{                                                                                                                       \
    threadgroup float red[32][RPS];                                                                                     \
    int set = int(sg) / KS, ks = int(sg) % KS;                                                                          \
    int row0 = (int(tg) * (int(nsg) / KS) + set) * RPS;                                                                 \
    float part[RPS];                                                                                                    \
    for (int r = 0; r < RPS; r++) part[r] = 0.0f;                                                                       \
    if (row0 < rows) LANEFN(w, x, XH, rows, nb, row0, ks * 32 + int(lane), 32 * KS, part);                              \
    for (int r = 0; r < RPS; r++) part[r] = simd_sum(part[r]);                                                          \
    if (KS > 1) {                                                                                                       \
        if (lane == 0u) for (int r = 0; r < RPS; r++) red[sg][r] = part[r];                                             \
        threadgroup_barrier(mem_flags::mem_threadgroup);                                                                \
        if (ks == 0 && lane == 0u) for (int r = 0; r < RPS; r++) {                                                      \
            float t = 0.0f;                                                                                             \
            for (int k = 0; k < KS; k++) t += red[set * KS + k][r];                                                     \
            part[r] = t;                                                                                                \
        }                                                                                                               \
    }                                                                                                                   \
    if (ks == 0 && lane == 0u && row0 < rows) for (int r = 0; r < RPS; r++) {                                           \
        int o = obase + row0 + r;                                                                                       \
        if (row0 + r < rows) out[o] = gk_res(has_res, res + o, part[r]);                                                \
    }                                                                                                                   \
}
#ifndef GK_LANES_ONLY
// The stream shapes of std.gpu.kquant (ADR 1461, the best of tools/gpu/kbench/kstream.ail on the M2, half activations).
GK4QS_LANE(8, 32)
GK4QS_LANE(1, 32)
GK4QS_LANE(1, 16)
GK6BS_LANE(8)
GK6BS_LANE(1)
GEMVKS(gemv_q4ks32_r8_x1, gk4qs32_lane_8, 8, 1, 1)
GEMVKS(gemv_q4ks32_r1_x1, gk4qs32_lane_1, 1, 1, 1)
GEMVKS(gemv_q4ks16_r1_k2_x1, gk4qs16_lane_1, 1, 1, 2)
GEMVKS(gemv_q6kbs_r8_x1, gk6bs_lane_8, 8, 1, 1)
GEMVKS(gemv_q6kbs_r1_x1, gk6bs_lane_1, 1, 1, 1)
// The NVIDIA shapes (ADR 1461 amendment, the best of kstream on an RTX 3070 under both CUDA and Vulkan): Q4_K 8 bytes of
// qs a part, Q6_K as above.
GK4QS_LANE(8, 8)
GK4QS_LANE(2, 8)
GK6BS_LANE(4)
GEMVKS(gemv_q4ks8_r8_x1, gk4qs8_lane_8, 8, 1, 1)
GEMVKS(gemv_q4ks8_r8_k4_x1, gk4qs8_lane_8, 8, 1, 4)
GEMVKS(gemv_q4ks8_r2_x1, gk4qs8_lane_2, 2, 1, 1)
GEMVKS(gemv_q6kbs_r8_k2_x1, gk6bs_lane_8, 8, 1, 2)
GEMVKS(gemv_q6kbs_r4_x1, gk6bs_lane_4, 4, 1, 1)
GK4Q_LANE(8, 8)
GK4Q_LANE(8, 32)
GK4Q_LANE(4, 8)
GK4Q_LANE(4, 32)
GEMVK(gemv_q4kq8_r8_x1, gk4q8_lane_8, 8, 1)
GEMVK(gemv_q4kq32_r8_x1, gk4q32_lane_8, 8, 1)
GEMVK(gemv_q4kq8_r4_x1, gk4q8_lane_4, 4, 1)
GEMVK(gemv_q4kq32_r4_x1, gk4q32_lane_4, 4, 1)
GEMVK(gemv_q4kq32_r4_x0, gk4q32_lane_4, 4, 0)
GEMVK2(gemv_q4kq6kb_r4_x1, gk4q32_lane_4, gk6b_lane_4, 4, 1)
GEMVK2(gemv_q4kq6kb_r4_x0, gk4q32_lane_4, gk6b_lane_4, 4, 0)
#endif
#endif
#endif
