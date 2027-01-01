// The stream form of gemvk.h (`GEMVKS`: SIMD groups of 32 lanes, each making `RPS` rows from short runs of loads) for the other
// GGUF formats (std.gpu.53), after gemvk.h and gemmb.h in one library. gemmb.h's own kernels give a row to one thread, which
// reads the weights of a whole row one after the other: on the M2 a Q8_0 model wrote with about half of the memory's speed.
// A lane function has the arguments of gemvk.h's: rows of `nb` blocks at `w`, activations `x` (halves with `xh`), rows
// `row0 ..` (one past `rows` repeats the last), the parts `lane`, `lane + stride`, ... of each row, the sums in `part`.

// Q8_0: a part is `Q` (8, 16 or 32) weights of a block. The weights are read 8 at a time as 16-bit words: a block is 34 bytes,
// so its weights are at a multiple of 2 bytes only.
#define GK8_LANE(RPS, Q) \
static inline void gk8_##Q##_lane_##RPS(GK_DEV const uchar *w, GK_DEV const void *x, int xh, int rows, int nb, int row0, \
                                        int lane, int stride, GK_THREAD float *part) { \
    for (int r = 0; r < RPS; r++) part[r] = 0.0f; \
    for (int u = lane; u < nb * (32 / Q); u += stride) { \
        int blk = u / (32 / Q), o = u % (32 / Q) * Q; \
        float4 xs[Q / 4]; \
        for (int k = 0; k < Q / 4; k++) { \
            int at = blk * 32 + o + 4 * k; \
            xs[k] = xh ? float4(*(GK_DEV const half4 *)((GK_DEV const half *)x + at)) \
                       : float4(*(GK_DEV const float4 *)((GK_DEV const float *)x + at)); \
        } \
        for (int r = 0; r < RPS; r++) { \
            int row = row0 + r < rows ? row0 + r : rows - 1; \
            GK_DEV const uchar *bp = w + (ulong)row * (ulong)(nb * 34) + (ulong)blk * 34ul; \
            float4 a = float4(0.0f); \
            for (int k = 0; k < Q / 8; k++) { \
                ushort4 v = ushort4(*(GK_DEV const packed_ushort4 *)(bp + 2 + o + 8 * k)); \
                a = fma(float4(as_type<char4>(ushort2(v.x, v.y))), xs[2 * k], a); \
                a = fma(float4(as_type<char4>(ushort2(v.z, v.w))), xs[2 * k + 1], a); \
            } \
            part[r] = fma(gk_half(((GK_DEV const ushort *)bp)[0]), (a.x + a.y) + (a.z + a.w), part[r]); \
        } \
    } \
}

// Any format of gemmb.h: a part is a chunk of 32 weights, dequantised by `gb_w_FMT`. `BN` weights and `BB` bytes a block.
#define GKB_LANE(FMT, BN, BB, RPS) \
static inline void gkb_##FMT##_lane_##RPS(GK_DEV const uchar *w, GK_DEV const void *x, int xh, int rows, int nb, int row0, \
                                          int lane, int stride, GK_THREAD float *part) { \
    for (int r = 0; r < RPS; r++) part[r] = 0.0f; \
    for (int c = lane; c < nb * (BN / 32); c += stride) { \
        float xs[32]; \
        gk_acts(x, 32 * c, 32, xh, xs); \
        for (int r = 0; r < RPS; r++) { \
            int row = row0 + r < rows ? row0 + r : rows - 1; \
            float v[32]; \
            gb_w_##FMT(w + (ulong)row * (ulong)(nb * BB), c, v); \
            float a = part[r]; \
            for (int k = 0; k < 32; k++) a = fma(v[k], xs[k], a); \
            part[r] = a; \
        } \
    } \
}
