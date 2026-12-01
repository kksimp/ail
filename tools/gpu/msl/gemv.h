// The fast float product of an MLX 4-bit matrix by one `f32` vector (std.gpu.52): the weights are dequantised in registers and
// multiplied by the activations in single precision with fused multiply-adds, the way the quantised matrix-vector kernels of
// other GPU inference engines work. No activation packing, no integer sums, no fold: the output is `out[row] = dot` (plus
// `res[row]` where `has_res`), the bias of a row is not added here (the kernel that uses it adds it).
//
// It is an opt-in mode and not a profile: the order of the sums is the GPU's own (a SIMD group's lanes take chunks of a row and
// `simd_sum` adds the lanes), so its bits are not the CPU reference's and may differ between GPU families. The exact integer modes
// stay as the options that give those bits.
//
// Layout (type.bytes.24): a row has `rb` bytes; the group `g` of `gb` bytes at `g * gb` holds `2 * gb` columns, the low nibbles
// of its bytes the first `gb` columns of the group and the high nibbles the next `gb`. Weight = scale * nibble + bias, with the
// half-precision (`sfmt` 0) or bfloat16 (`sfmt` 1) scale and bias of (row, group) at `row * groups + g`.
//
// Work: a SIMD group of 32 threads makes `GEMV_RPS` rows; a thread takes 16-byte chunks of a row (32 weights: 16 low-nibble
// columns and the 16 columns `gb` further on), `c = lane, lane + 32, ...`, reads the 32 activations once and uses them for every row,
// and reads the 16 weight bytes of each row as one 128-bit load, so the 32 lanes read 512 contiguous bytes of a row at a time. A
// threadgroup has `GEMV_NSG` SIMD groups. `gb` is a multiple of 16.
#ifndef GEMV_H
#define GEMV_H
#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#endif
#ifndef GEMV_RPS
#define GEMV_RPS 4
#endif
#ifndef GEMV_NSG
#define GEMV_NSG 2
#endif

static inline float gemv_scale(ushort h, int sfmt) {
    return sfmt == 1 ? as_type<float>(uint(h) << 16) : float(as_type<half>(h));
}

// The sum, over the chunks `c = lane, lane + 32, ...` of the row's `nchunk`, of the chunk's contribution to the dot product of
// `GEMV_RPS` rows from `row0` (a row past `rows` repeats the last one and its sum is not stored). Returns the lane's partial sums.
static inline void gemv_lane(
    device const uchar *w,
    device const float4 *x4,
    device const ushort *sc,
    device const ushort *bi,
    int rows,
    int groups,
    int rb,
    int gb,
    int sfmt,
    int row0,
    int lane,
    thread float *part) {
    int cpg = gb / 16;
    int nchunk = groups * cpg;
    for (int r = 0; r < GEMV_RPS; r++) part[r] = 0.0f;
    for (int c = lane; c < nchunk; c += 32) {
        int g = c / cpg;
        int h = c - g * cpg;
        int col = g * 2 * gb + 16 * h;
        device const float4 *xl = x4 + col / 4;
        device const float4 *xh = xl + gb / 4;
        float4 l0 = xl[0], l1 = xl[1], l2 = xl[2], l3 = xl[3];
        float4 h0 = xh[0], h1 = xh[1], h2 = xh[2], h3 = xh[3];
        float4 sx4 = (l0 + l1) + (l2 + l3) + ((h0 + h1) + (h2 + h3));
        float sumx = (sx4.x + sx4.y) + (sx4.z + sx4.w);
        for (int r = 0; r < GEMV_RPS; r++) {
            int row = row0 + r < rows ? row0 + r : rows - 1;
            device const uint4 *wp = (device const uint4 *)(w + ulong(row) * ulong(rb) + ulong(g) * ulong(gb) + ulong(16 * h));
            uint4 v = wp[0];
            float4 a = float4(as_type<uchar4>(v.x & 0x0F0F0F0Fu)) * l0;
            a = fma(float4(as_type<uchar4>(v.y & 0x0F0F0F0Fu)), l1, a);
            a = fma(float4(as_type<uchar4>(v.z & 0x0F0F0F0Fu)), l2, a);
            a = fma(float4(as_type<uchar4>(v.w & 0x0F0F0F0Fu)), l3, a);
            a = fma(float4(as_type<uchar4>((v.x >> 4) & 0x0F0F0F0Fu)), h0, a);
            a = fma(float4(as_type<uchar4>((v.y >> 4) & 0x0F0F0F0Fu)), h1, a);
            a = fma(float4(as_type<uchar4>((v.z >> 4) & 0x0F0F0F0Fu)), h2, a);
            a = fma(float4(as_type<uchar4>((v.w >> 4) & 0x0F0F0F0Fu)), h3, a);
            float d = (a.x + a.y) + (a.z + a.w);
            float s = gemv_scale(sc[row * groups + g], sfmt);
            float b = gemv_scale(bi[row * groups + g], sfmt);
            part[r] = fma(s, d, fma(b, sumx, part[r]));
        }
    }
}

#ifdef __METAL_VERSION__
// Buffers: 0 weights, 1 `x` (`f32`, `groups * 2 * gb` numbers), 2 `sc`, 3 `bi` (16-bit scales and biases, `rows * groups` each),
// 4 `res`, 5 `out`. Constants: 6 rows, 7 groups, 8 rb, 9 gb, 10 sfmt, 11 has_res. A threadgroup is `GEMV_NSG` SIMD groups of 32
// threads, `GEMV_NSG * GEMV_RPS` rows.
kernel void gemv_u4f(
    device const uchar *w [[buffer(0)]],
    device const float4 *x4 [[buffer(1)]],
    device const ushort *sc [[buffer(2)]],
    device const ushort *bi [[buffer(3)]],
    device const float *res [[buffer(4)]],
    device float *out [[buffer(5)]],
    constant int &rows [[buffer(6)]],
    constant int &groups [[buffer(7)]],
    constant int &rb [[buffer(8)]],
    constant int &gb [[buffer(9)]],
    constant int &sfmt [[buffer(10)]],
    constant int &has_res [[buffer(11)]],
    uint tg [[threadgroup_position_in_grid]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    int row0 = (int(tg) * GEMV_NSG + int(sg)) * GEMV_RPS;
    if (row0 >= rows) return;
    float part[GEMV_RPS];
    gemv_lane(w, x4, sc, bi, rows, groups, rb, gb, sfmt, row0, int(lane), part);
    for (int r = 0; r < GEMV_RPS; r++) {
        float t = simd_sum(part[r]);
        if (lane == 0 && row0 + r < rows) out[row0 + r] = has_res != 0 ? res[row0 + r] + t : t;
    }
}
#endif
#endif
