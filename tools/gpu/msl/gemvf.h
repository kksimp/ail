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
// A whole group a lane (64 columns, 32 bytes of each row): one scale and one bias load and one activation sum a group, the
// group's dot in one float4 chain. Options:
//   XH   1: the activations are half-precision numbers (`x` holds `groups * 64` halves), half the activation reads
//   PK   1: scales and biases packed beside the weights, records of 4 groups: 128 bytes of weights, then the 4 scales and the
//        4 biases (144 bytes a record, `rb` = groups / 4 * 144); 0: the usual separate arrays
//   TGX  1: the threadgroup first copies the activations into threadgroup memory (XH 1 only; at most 2048 columns)
#define GEMVG(NAME, RPS, XH, PK, TGX)                                                                                   \
kernel void NAME(                                                                                                       \
    device const uchar *w [[buffer(0)]],                                                                                \
    device const void *xv [[buffer(1)]],                                                                                \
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
    uint tid [[thread_index_in_threadgroup]],                                                                           \
    uint lane [[thread_index_in_simdgroup]])                                                                            \
{                                                                                                                       \
    threadgroup half4 xsh[TGX ? 512 : 1];                                                                               \
    if (TGX) {                                                                                                          \
        device const half4 *src = (device const half4 *)xv;                                                            \
        for (int i = int(tid); i < groups * 16; i += int(nsg) * 32) xsh[i] = src[i];                                    \
        threadgroup_barrier(mem_flags::mem_threadgroup);                                                                \
    }                                                                                                                   \
    int row0 = (int(tg) * int(nsg) + int(sg)) * RPS;                                                                    \
    if (row0 >= rows) return;                                                                                           \
    float part[RPS];                                                                                                    \
    for (int r = 0; r < RPS; r++) part[r] = 0.0f;                                                                       \
    for (int g = int(lane); g < groups; g += 32) {                                                                      \
        uint4 wv[RPS][2];                                                                                               \
        ushort sv[RPS], bv[RPS];                                                                                        \
        for (int r = 0; r < RPS; r++) {                                                                                 \
            int row = row0 + r < rows ? row0 + r : rows - 1;                                                            \
            device const uchar *rp = w + ulong(row) * ulong(rb);                                                        \
            if (PK) {                                                                                                   \
                device const uchar *rec = rp + (g / 4) * 144;                                                           \
                device const uint4 *wp = (device const uint4 *)(rec + (g % 4) * 32);                                   \
                wv[r][0] = wp[0]; wv[r][1] = wp[1];                                                                     \
                sv[r] = ((device const ushort *)(rec + 128))[g % 4];                                                    \
                bv[r] = ((device const ushort *)(rec + 136))[g % 4];                                                    \
            } else {                                                                                                    \
                device const uint4 *wp = (device const uint4 *)(rp + g * 32);                                           \
                wv[r][0] = wp[0]; wv[r][1] = wp[1];                                                                     \
                sv[r] = sc[row * groups + g];                                                                           \
                bv[r] = bi[row * groups + g];                                                                           \
            }                                                                                                           \
        }                                                                                                               \
        float4 lo[8], hi[8];                                                                                            \
        for (int q = 0; q < 8; q++) {                                                                                   \
            float4 u0, u1;                                                                                              \
            if (TGX) { u0 = float4(xsh[g * 16 + 2 * q]); u1 = float4(xsh[g * 16 + 2 * q + 1]); }                        \
            else if (XH) { device const half4 *xp = (device const half4 *)xv + g * 16; u0 = float4(xp[2 * q]); u1 = float4(xp[2 * q + 1]); } \
            else { device const float4 *xp = (device const float4 *)xv + g * 16; u0 = xp[2 * q]; u1 = xp[2 * q + 1]; } \
            lo[q] = float4(u0.x, u0.z, u1.x, u1.z);                                                                     \
            hi[q] = float4(u0.y, u0.w, u1.y, u1.w);                                                                     \
        }                                                                                                               \
        float4 sx4 = float4(0.0f);                                                                                      \
        for (int q = 0; q < 8; q++) sx4 += lo[q] + hi[q];                                                               \
        float sumx = (sx4.x + sx4.y) + (sx4.z + sx4.w);                                                                 \
        for (int r = 0; r < RPS; r++) {                                                                                 \
            float4 a = float4(0.0f);                                                                                    \
            for (int e = 0; e < 2; e++) {                                                                               \
                uint4 v = wv[r][e];                                                                                     \
                a = fma(float4(as_type<uchar4>(v.x & 0x0F0F0F0Fu)), lo[4 * e], a);                                      \
                a = fma(float4(as_type<uchar4>(v.y & 0x0F0F0F0Fu)), lo[4 * e + 1], a);                                  \
                a = fma(float4(as_type<uchar4>(v.z & 0x0F0F0F0Fu)), lo[4 * e + 2], a);                                  \
                a = fma(float4(as_type<uchar4>(v.w & 0x0F0F0F0Fu)), lo[4 * e + 3], a);                                  \
                a = fma(float4(as_type<uchar4>((v.x >> 4) & 0x0F0F0F0Fu)), hi[4 * e], a);                               \
                a = fma(float4(as_type<uchar4>((v.y >> 4) & 0x0F0F0F0Fu)), hi[4 * e + 1], a);                           \
                a = fma(float4(as_type<uchar4>((v.z >> 4) & 0x0F0F0F0Fu)), hi[4 * e + 2], a);                           \
                a = fma(float4(as_type<uchar4>((v.w >> 4) & 0x0F0F0F0Fu)), hi[4 * e + 3], a);                           \
            }                                                                                                           \
            float d = (a.x + a.y) + (a.z + a.w);                                                                        \
            part[r] = fma(gemvf_scale(sv[r], sfmt), d, fma(gemvf_scale(bv[r], sfmt), sumx, part[r]));                   \
        }                                                                                                               \
    }                                                                                                                   \
    for (int r = 0; r < RPS; r++) {                                                                                     \
        float t = simd_sum(part[r]);                                                                                    \
        if (lane == 0u && row0 + r < rows) out[row0 + r] = has_res != 0 ? res[row0 + r] + t : t;                       \
    }                                                                                                                   \
}

GEMVG(gemvg_r2_x0_p0_t0, 2, 0, 0, 0)
GEMVG(gemvg_r4_x0_p0_t0, 4, 0, 0, 0)
GEMVG(gemvg_r2_x1_p0_t0, 2, 1, 0, 0)
GEMVG(gemvg_r4_x1_p0_t0, 4, 1, 0, 0)
GEMVG(gemvg_r2_x0_p1_t0, 2, 0, 1, 0)
GEMVG(gemvg_r4_x0_p1_t0, 4, 0, 1, 0)
GEMVG(gemvg_r2_x1_p1_t0, 2, 1, 1, 0)
GEMVG(gemvg_r4_x1_p1_t0, 4, 1, 1, 0)
GEMVG(gemvg_r2_x1_p0_t1, 2, 1, 0, 1)
GEMVG(gemvg_r4_x1_p0_t1, 4, 1, 0, 1)
GEMVG(gemvg_r4_x1_p1_t1, 4, 1, 1, 1)
#endif
