// std.gpu.68 (std.gpu.dense): the product on tensor cores, through the 16 x 16 cooperative matrices of std.gpu.61 (CUDA and
// Vulkan only, never for Metal). dense.h includes it where DN_COOP is 1; bindings and epilogue are `dense_gemm`'s.
// A threadgroup of 256 threads (8 SIMD groups) makes a tile of DN_BM tokens (a multiple of 32) by DN_BN rows (of 64), DC_CK columns
// a step: SIMD group s sums tokens 16 (s / 4) + 32 i by rows 16 (s % 4) + 64 j, 16 x 16 each. Weights and activations go
// through threadgroup memory as halves, sums are f32. With DN_SPLIT an activation is two halves, its first 11 bits and the rest
// rounded, multiplied in turn: 22 of its 24 bits, f32's sums but for the last digit. The loads of a step are issued before the
// products of the step before it, so they run beside them.
#ifndef DC_CK
#define DC_CK 32
#endif
// rows of tiles made together: a group of tiles that run at the same time shares its weights and activations in the card's cache
#define DC_PAN 8
// numbers a row of a tile: the step's columns and 8 unused, so that rows start at multiples of 16 bytes in different banks
#define DC_LD (DC_CK + 8)
// accumulators a SIMD group along the tokens and the rows, and vectors of four numbers a thread loads a step
#define DC_TM (DN_BM / 32)
#define DC_TN (DN_BN / 64)
#define DC_NX (DN_BM * DC_CK / 1024)
#define DC_NW (DN_BN * DC_CK / 1024)
#define DC_KV (DC_CK / 4)

// Four halves into a tile.
#define DC_PUT4(a, i, h) \
    a[(i)] = h.x; \
    a[(i) + 1] = h.y; \
    a[(i) + 2] = h.z; \
    a[(i) + 3] = h.w;

// A step's vectors: thread `tid` has column `lc` (a multiple of 4) of tile rows `lr + DC_LR q`.
#define DC_LR (1024 / DC_CK)

// The step's activations and weights, columns `k0 ..`, zeros outside the matrix. `whole`: rows of the weights and of `x` are whole
// vectors aligned to their size.
#define DC_LOAD(k0) \
    for (int q = 0; q < DC_NX; q++) u[q] = float4(0.0f); \
    for (int q = 0; q < DC_NW; q++) v[q] = half4(half(0.0f)); \
    if ((k0) + lc < cols) { \
        if (whole) { \
            for (int q = 0; q < DC_NX; q++) \
                if (tin[q]) u[q] = *(device const float4 *)(x + (xo[q] + long(k0))); \
            for (int q = 0; q < DC_NW; q++) \
                if (rin[q]) v[q] = dc_w(*(device const ushort4 *)(w + (wo[q] + long(k0)))); \
        } else { \
            for (int q = 0; q < DC_NX; q++) \
                if (tin[q]) u[q] = dn_x(x + (xo[q] + long(k0)), cols - (k0) - lc); \
            for (int q = 0; q < DC_NW; q++) \
                if (rin[q]) v[q] = half4(dn_w(w + (wo[q] + long(k0)), cols - (k0) - lc)); \
        } \
    }

static inline half4 dc_w(ushort4 h) {
#if DN_BF16
    return half4(as_type<float4>(uint4(h) << 16u));
#else
    return as_type<half4>(h);
#endif
}

kernel void dense_coop(
    device const ushort *w [[buffer(0)]],
    device const float *x [[buffer(1)]],
    device const float *bias [[buffer(2)]],
    device float *out [[buffer(3)]],
    constant int &rows [[buffer(4)]],
    constant int &cols [[buffer(5)]],
    constant int &ntok [[buffer(6)]],
    constant int &wat [[buffer(7)]],
    constant int &hasb [[buffer(8)]],
    constant int &ostride [[buffer(9)]],
    constant int &obase [[buffer(10)]],
    constant int &add [[buffer(11)]],
    uint tg [[threadgroup_position_in_grid]],
    uint tid [[thread_index_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]]) {
    threadgroup half xs[DN_BM * DC_LD];
#if DN_SPLIT
    threadgroup half xl[DN_BM * DC_LD];
#endif
    threadgroup half ws[DN_BN * DC_LD];
    // a quarter of the threads' sums at a time on their way out: 16 tokens by 64 rows
    threadgroup float cs[1024];
    int nrt = (rows + DN_BN - 1) / DN_BN;
    // DC_PAN rows of tiles at a time, all the tokens of those
    int ntt = (ntok + DN_BM - 1) / DN_BM;
    int pan = int(tg) / (DC_PAN * ntt);
    int pw = min(nrt - pan * DC_PAN, DC_PAN);
    int inp = int(tg) - pan * DC_PAN * ntt;
    int r0 = (pan * DC_PAN + inp % pw) * DN_BN;
    int t0 = (inp / pw) * DN_BM;
    bool whole = cols % 4 == 0 && wat % 4 == 0;
    int st = int(sg) / 4 * 16;
    int sr = int(sg) % 4 * 16;
    coop_float16x16_acc acc[DC_TM][DC_TN];
    for (int i = 0; i < DC_TM; i++)
        for (int j = 0; j < DC_TN; j++) acc[i][j] = coop_float16x16_acc(0.0f);
    int lr = int(tid / uint(DC_KV));
    int lc = int(tid % uint(DC_KV)) * 4;
    int at = lr * DC_LD + lc;
    bool tin[DC_NX];
    long xo[DC_NX];
    bool rin[DC_NW];
    long wo[DC_NW];
    for (int q = 0; q < DC_NX; q++) {
        tin[q] = t0 + lr + DC_LR * q < ntok;
        xo[q] = long(t0 + lr + DC_LR * q) * long(cols) + long(lc);
    }
    for (int q = 0; q < DC_NW; q++) {
        rin[q] = r0 + lr + DC_LR * q < rows;
        wo[q] = long(wat) + long(r0 + lr + DC_LR * q) * long(cols) + long(lc);
    }
    float4 u[DC_NX];
    half4 v[DC_NW];
    DC_LOAD(0)
    for (int k0 = 0; k0 < cols; k0 += DC_CK) {
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (int q = 0; q < DC_NX; q++) {
#if DN_SPLIT
            // the high half by its bits: a driver may take `float(half(x))` for `x`, and the rest would be 0
            float4 f = as_type<float4>(as_type<uint4>(u[q]) & uint4(0xFFFFE000u));
#else
            float4 f = u[q];
#endif
            half4 h = half4(f);
            DC_PUT4(xs, at + DC_LR * DC_LD * q, h);
#if DN_SPLIT
            half4 l = half4(u[q] - f);
            DC_PUT4(xl, at + DC_LR * DC_LD * q, l);
#endif
        }
        for (int q = 0; q < DC_NW; q++) {
            DC_PUT4(ws, at + DC_LR * DC_LD * q, v[q]);
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
        if (k0 + DC_CK < cols) {
            DC_LOAD(k0 + DC_CK)
        }
        for (int kk = 0; kk < DC_CK; kk += 16) {
            coop_half16x16_a a[DC_TM];
#if DN_SPLIT
            coop_half16x16_a al[DC_TM];
#endif
            coop_half16x16_b b[DC_TN];
            for (int i = 0; i < DC_TM; i++) coop_load(a[i], xs + (st + 32 * i) * DC_LD + kk, DC_LD, 0);
#if DN_SPLIT
            for (int i = 0; i < DC_TM; i++) coop_load(al[i], xl + (st + 32 * i) * DC_LD + kk, DC_LD, 0);
#endif
            // a row of the weights' tile is a column of the product's B: column-major
            for (int j = 0; j < DC_TN; j++) coop_load(b[j], ws + (sr + 64 * j) * DC_LD + kk, DC_LD, 1);
            for (int i = 0; i < DC_TM; i++)
                for (int j = 0; j < DC_TN; j++) {
                    coop_multiply_accumulate(acc[i][j], a[i], b[j], acc[i][j]);
#if DN_SPLIT
                    coop_multiply_accumulate(acc[i][j], al[i], b[j], acc[i][j]);
#endif
                }
        }
    }
    for (int i = 0; i < DC_TM; i++)
        for (int j = 0; j < DC_TN; j++)
            for (int s = 0; s < 2; s++) {
                threadgroup_barrier(mem_flags::mem_threadgroup);
                if (int(sg) / 4 == s) coop_store(acc[i][j], cs + sr, 64, 0);
                threadgroup_barrier(mem_flags::mem_threadgroup);
                for (int e = int(tid); e < 1024; e += 256) {
                    int t = t0 + 32 * i + 16 * s + e / 64;
                    int r = r0 + 64 * j + e % 64;
                    if (t < ntok && r < rows) {
                        DN_PUT(t, r, cs[e]);
                    }
                }
            }
}
