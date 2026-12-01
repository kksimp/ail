// Timing variants of the fast float product (std.gpu.52, `gemv_u4f` of gemv.h): the same math (weights dequantised in
// registers, f32 fused multiply-adds, `simd_sum` over the lanes), with the work shape a choice. Used by tools/gpu/prod only.
//   RPS  rows a SIMD group (the activations of a chunk are read once for all of them)
//   CPL  16-byte chunks of a row a lane takes at a step (2: 32 contiguous bytes a lane, more loads in flight)
// A SIMD group's lanes take chunks c = CPL * (lane + 32 k) .. + CPL - 1 of the row; a threadgroup is as many SIMD groups as the
// dispatch gives it. With RPS 4 and CPL 1 it is gemv_u4f's order of operations.
// Buffers: 0 weights, 1 `x` (f32), 2 `sc`, 3 `bi`, 4 `res`, 5 `out`. Constants: 6 rows, 7 groups, 8 rb, 9 gb, 10 sfmt, 11 has_res.
#ifndef GEMVF_H
#define GEMVF_H
#include <metal_stdlib>
using namespace metal;

static inline float gemvf_scale(ushort h, int sfmt) {
    return sfmt == 1 ? as_type<float>(uint(h) << 16) : float(as_type<half>(h));
}

#define GEMVF(NAME, RPS, CPL)                                                                                           \
kernel void NAME(                                                                                                       \
    device const uchar *w [[buffer(0)]],                                                                                \
    device const float4 *x4 [[buffer(1)]],                                                                              \
    device const ushort *sc [[buffer(2)]],                                                                              \
    device const ushort *bi [[buffer(3)]],                                                                              \
    device const float *res [[buffer(4)]],                                                                              \
    device float *out [[buffer(5)]],                                                                                    \
    constant int &rows [[buffer(6)]],                                                                                   \
    constant int &groups [[buffer(7)]],                                                                                 \
    constant int &rb [[buffer(8)]],                                                                                     \
    constant int &gb [[buffer(9)]],                                                                                     \
    constant int &sfmt [[buffer(10)]],                                                                                  \
    constant int &has_res [[buffer(11)]],                                                                               \
    uint tg [[threadgroup_position_in_grid]],                                                                           \
    uint sg [[simdgroup_index_in_threadgroup]],                                                                         \
    uint nsg [[simdgroups_per_threadgroup]],                                                                            \
    uint lane [[thread_index_in_simdgroup]])                                                                            \
{                                                                                                                       \
    int row0 = (int(tg) * int(nsg) + int(sg)) * RPS;                                                                    \
    if (row0 >= rows) return;                                                                                           \
    int cpg = gb / 16;                                                                                                  \
    int nchunk = groups * cpg;                                                                                          \
    float part[RPS];                                                                                                    \
    for (int r = 0; r < RPS; r++) part[r] = 0.0f;                                                                       \
    for (int c0 = int(lane) * CPL; c0 < nchunk; c0 += 32 * CPL) {                                                       \
        uint4 wv[RPS][CPL];                                                                                             \
        for (int r = 0; r < RPS; r++) {                                                                                 \
            int row = row0 + r < rows ? row0 + r : rows - 1;                                                            \
            device const uint4 *wp = (device const uint4 *)(w + ulong(row) * ulong(rb)) + c0;                         \
            for (int e = 0; e < CPL; e++) wv[r][e] = c0 + e < nchunk ? wp[e] : uint4(0u);                               \
        }                                                                                                               \
        for (int e = 0; e < CPL; e++) {                                                                                 \
            int c = c0 + e;                                                                                             \
            if (c >= nchunk) break;                                                                                     \
            int g = c / cpg;                                                                                            \
            int h = c - g * cpg;                                                                                        \
            device const float4 *xp = x4 + (g * 2 * gb + 32 * h) / 4;                                                  \
            float4 u0 = xp[0], u1 = xp[1], u2 = xp[2], u3 = xp[3], u4 = xp[4], u5 = xp[5], u6 = xp[6], u7 = xp[7];      \
            float4 l0 = float4(u0.x, u0.z, u1.x, u1.z), h0 = float4(u0.y, u0.w, u1.y, u1.w);                            \
            float4 l1 = float4(u2.x, u2.z, u3.x, u3.z), h1 = float4(u2.y, u2.w, u3.y, u3.w);                            \
            float4 l2 = float4(u4.x, u4.z, u5.x, u5.z), h2 = float4(u4.y, u4.w, u5.y, u5.w);                            \
            float4 l3 = float4(u6.x, u6.z, u7.x, u7.z), h3 = float4(u6.y, u6.w, u7.y, u7.w);                            \
            float4 sx4 = (l0 + l1) + (l2 + l3) + ((h0 + h1) + (h2 + h3));                                               \
            float sumx = (sx4.x + sx4.y) + (sx4.z + sx4.w);                                                             \
            for (int r = 0; r < RPS; r++) {                                                                             \
                int row = row0 + r < rows ? row0 + r : rows - 1;                                                        \
                uint4 v = wv[r][e];                                                                                     \
                float4 a = float4(as_type<uchar4>(v.x & 0x0F0F0F0Fu)) * l0;                                             \
                a = fma(float4(as_type<uchar4>(v.y & 0x0F0F0F0Fu)), l1, a);                                             \
                a = fma(float4(as_type<uchar4>(v.z & 0x0F0F0F0Fu)), l2, a);                                             \
                a = fma(float4(as_type<uchar4>(v.w & 0x0F0F0F0Fu)), l3, a);                                             \
                a = fma(float4(as_type<uchar4>((v.x >> 4) & 0x0F0F0F0Fu)), h0, a);                                      \
                a = fma(float4(as_type<uchar4>((v.y >> 4) & 0x0F0F0F0Fu)), h1, a);                                      \
                a = fma(float4(as_type<uchar4>((v.z >> 4) & 0x0F0F0F0Fu)), h2, a);                                      \
                a = fma(float4(as_type<uchar4>((v.w >> 4) & 0x0F0F0F0Fu)), h3, a);                                      \
                float d = (a.x + a.y) + (a.z + a.w);                                                                    \
                float s = gemvf_scale(sc[row * groups + g], sfmt);                                                      \
                float b = gemvf_scale(bi[row * groups + g], sfmt);                                                      \
                part[r] = fma(s, d, fma(b, sumx, part[r]));                                                             \
            }                                                                                                           \
        }                                                                                                               \
    }                                                                                                                   \
    for (int r = 0; r < RPS; r++) {                                                                                     \
        float t = simd_sum(part[r]);                                                                                    \
        if (lane == 0u && row0 + r < rows) out[row0 + r] = has_res != 0 ? res[row0 + r] + t : t;                       \
    }                                                                                                                   \
}

GEMVF(gemvf_r1_c1, 1, 1)
GEMVF(gemvf_r2_c1, 2, 1)
GEMVF(gemvf_r4_c1, 4, 1)
GEMVF(gemvf_r8_c1, 8, 1)
GEMVF(gemvf_r1_c2, 1, 2)
GEMVF(gemvf_r2_c2, 2, 2)
GEMVF(gemvf_r4_c2, 4, 2)
GEMVF(gemvf_r8_c2, 8, 2)
#endif
