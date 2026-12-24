// std.gpu.71 (std.gpu.dense): the product of `dense_gemm` over weights rearranged once, for Metal only (kksimp/ail#3001).
// dense.h includes it where DN_SG is 0. A threadgroup is one SIMD group that makes 32 tokens by 32 rows from 8 x 8
// fragments, its weights and activations straight from the device: no threadgroup memory and no barrier.
//
// The packed matrix: strips of 32 rows, the last one filled with zeros; in a strip, 8 columns after another (the last
// filled with zeros); in those, the four transposed 8 x 8 fragments of the strip's 4 x 8 rows, each as 32 pairs of numbers in
// the order of the lanes that hold them. So 16-bit number ((strip * groups + c) * 4 + j) * 64 + 2 * lane + e, `groups` the
// columns by 8 rounded up, is row 32 strip + 8 j + fn + e, column 8 c + fm, for that lane's `fm` and `fn`.

// buffers: 0 the matrix (`rows` x `cols` 16-bit numbers from number `wat`), 1 the packed one, written from number `at`;
// `n` its numbers, one a thread
kernel void dense_pack(
    device const ushort *w [[buffer(0)]],
    device ushort *o [[buffer(1)]],
    constant int &rows [[buffer(2)]],
    constant int &cols [[buffer(3)]],
    constant int &wat [[buffer(4)]],
    constant int &at [[buffer(5)]],
    constant int &n [[buffer(6)]],
    uint i [[thread_position_in_grid]]) {
    if (int(i) >= n) return;
    int groups = (cols + 7) / 8;
    int e = int(i) % 2;
    int lane = int(i) / 2 % 32;
    int f = int(i) / 64;
    int c = f / 4 % groups;
    int r = f / 4 / groups * 32 + f % 4 * 8 + (lane / 4 & 2) * 2 + lane % 2 * 2 + e;
    int k = c * 8 + (lane / 4 & 4) + lane / 2 % 4;
    ushort v = ushort(0);
    if (r < rows && k < cols) v = w[long(wat) + long(r) * long(cols) + long(k)];
    o[long(at) + long(i)] = v;
}

// A lane's pair of weights, widened to f32.
static inline float2 dp_w(device const ushort *p) {
    ushort2 h = *(device const packed_ushort2 *)p;
#if DN_BF16
    return as_type<float2>(uint2(h) << 16u);
#else
    return float2(as_type<half2>(h));
#endif
}

// A lane's pair of activations at `p`, of which `left` are in the row; zeros past them.
static inline float2 dp_x(device const float *p, int left) {
    float2 r = float2(0.0f, 0.0f);
    if (left >= 2) {
        r = float2(p[0], p[1]);
    } else if (left == 1) {
        r = float2(p[0], 0.0f);
    }
    return r;
}

// One step, the 8 columns from `k`: `xload(p)` is a lane's pair of activations at `p`.
#define DP_STEP(k, xload) \
    { \
        simdgroup_float8x8 a[4]; \
        simdgroup_float8x8 b[4]; \
        DN_UNROLL \
        for (int i = 0; i < 4; i++) { \
            float2 v = float2(0.0f, 0.0f); \
            if (8 * i < left) v = xload(xp + long(i) * long(8 * cols) + long(k)); \
            reinterpret_cast<thread float2 &>(a[i].thread_elements()) = v; \
        } \
        DN_UNROLL \
        for (int j = 0; j < 4; j++) reinterpret_cast<thread float2 &>(b[j].thread_elements()) = dp_w(wp + long((k) / 8 * 4 + j) * 64L); \
        DN_UNROLL \
        for (int i = 0; i < 4; i++) { \
            DN_UNROLL \
            for (int j = 0; j < 4; j++) simdgroup_multiply_accumulate(acc[i][j], a[i], b[j], acc[i][j]); \
        } \
    }
#define DP_WHOLE(p) float2(*(device const packed_float2 *)(p))
#define DP_LAST(p) dp_x(p, cols - k8 - fn)

// Buffers and constants as `dense_gemm`, but the weights are a packed matrix from 16-bit number `wat`.
kernel void dense_packed(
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
    uint lane [[thread_index_in_simdgroup]]) {
    // this lane's two numbers of an 8 x 8 fragment: row `fm`, columns `fn` and `fn + 1`
    int fm = (int(lane) / 4 & 4) + int(lane) / 2 % 4;
    int fn = (int(lane) / 4 & 2) * 2 + int(lane) % 2 * 2;
    int nrt = (rows + 31) / 32;
    int r0 = int(tg) % nrt * 32;
    int t0 = int(tg) / nrt * 32;
    int groups = (cols + 7) / 8;
    simdgroup_float8x8 acc[4][4];
    DN_UNROLL
    for (int i = 0; i < 4; i++) {
        DN_UNROLL
        for (int j = 0; j < 4; j++) acc[i][j] = simdgroup_float8x8(0.0f);
    }
    device const ushort *wp = w + (long(wat) + long(r0 / 32) * long(groups) * 256L + long(2 * int(lane)));
    device const float *xp = x + (long(t0 + fm) * long(cols) + long(fn));
    // this lane's tokens are t0 + fm + 8 i: those with 8 i < left are in the product
    int left = ntok - (t0 + fm);
    int k8 = cols / 8 * 8;
    for (int k = 0; k < k8; k += 8) DP_STEP(k, DP_WHOLE)
    // the last columns, fewer than 8: the packed matrix has zeros there, a token's row ends
    if (k8 < cols) DP_STEP(k8, DP_LAST)
    // unrolled in full, so `acc` is never indexed by a variable (see gemmx.h)
    DN_UNROLL
    for (int i = 0; i < 4; i++) {
        int t = t0 + 8 * i + fm;
        if (t >= ntok) continue;
        DN_UNROLL
        for (int j = 0; j < 4; j++) {
            int r = r0 + 8 * j + fn;
            float2 s = reinterpret_cast<thread float2 &>(acc[i][j].thread_elements());
            if (r < rows) {
                DN_PUT(t, r, s.x);
            }
            if (r + 1 < rows) {
                DN_PUT(t, r + 1, s.y);
            }
        }
    }
}
