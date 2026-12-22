// std.gpu.67 (std.gpu.conv): the windowed f32 product of 1-D convs; std/gpu/conv.ail holds it as CONV_MSL
// (tools/gpu/gen_conv_msl.py). Tested as C++ by tools/gpu/test_convwin.sh.
// A threadgroup of 256 threads (16 x 16) makes a tile of CV_TM keys by CV_TN heads, each thread CV_TM / 16 keys by
// CV_TN / 16 heads, CV_TK numbers a step through threadgroup memory. The includer may define the tile first:
// std.gpu.conv compiles 128 x 128 (8 x 8 a thread) for wide convs and 256 x 16 for convs of at most 16 heads.
#include <metal_stdlib>
using namespace metal;
#ifndef CV_TM
#define CV_TM 128
#endif
#ifndef CV_TN
#define CV_TN 128
#endif
#ifndef CV_TK
#define CV_TK 8
#endif
// before every loop over a thread's sums; empty leaves it to the compiler
#ifndef CV_UNROLL
#define CV_UNROLL
#endif
#define CV_RM (CV_TM / 16)
#define CV_RN (CV_TN / 16)
#define CV_PX (CV_TM + 4)
#define CV_PW (CV_TN + 4)
#define CV_LX ((CV_TK * CV_TM + 255) / 256)
#define CV_LW ((CV_TK * CV_TN + 255) / 256)
kernel void conv_win_f32(
    device const float *w [[buffer(0)]],
    device const float *x [[buffer(1)]],
    device const float *bias [[buffer(2)]],
    device const float *sa [[buffer(3)]],
    device const float *sib [[buffer(4)]],
    device const float *res [[buffer(5)]],
    device float *out [[buffer(6)]],
    constant int &n [[buffer(7)]],
    constant int &heads [[buffer(8)]],
    constant int &kk [[buffer(9)]],
    constant int &step [[buffer(10)]],
    constant int &xbase [[buffer(11)]],
    constant int &ch [[buffer(12)]],
    constant int &rj [[buffer(13)]],
    constant int &ostride [[buffer(14)]],
    constant int &om [[buffer(15)]],
    constant int &oa [[buffer(16)]],
    constant int &orows [[buffer(17)]],
    constant int &flags [[buffer(18)]],
    constant int &pw [[buffer(19)]],
    uint gid [[threadgroup_position_in_grid]],
    uint lid [[thread_position_in_threadgroup]])
{
    threadgroup float xs[CV_TK * CV_PX];
    threadgroup float ws[CV_TK * CV_PW];
    int tiles_n = (heads + CV_TN - 1) / CV_TN;
    int t0 = (int(gid) / tiles_n) * CV_TM;
    int h0 = (int(gid) % tiles_n) * CV_TN;
    int li = int(lid);
    int tx = li % 16;
    int ty = li / 16;
    float acc[CV_RM * CV_RN];
    CV_UNROLL
    for (int j = 0; j < CV_RM; j++) {
        CV_UNROLL
        for (int l = 0; l < CV_RN; l++) acc[j * CV_RN + l] = 0.0f;
    }
    for (int k0 = 0; k0 < kk; k0 += CV_TK) {
        for (int r = 0; r < CV_LX; r++) {
            int e = li + 256 * r;
            int i = e / CV_TK;
            int c = e % CV_TK;
            int k = k0 + c;
            int t = t0 + i;
            float v = 0.0f;
            if (i < CV_TM && t < n && k < kk) {
                int kc = k % ch;
                v = x[xbase + t * step + (k / ch) * rj + kc];
                if ((flags & 1) != 0) {
                    float q = sin(sa[kc] * v);
                    v = v + sib[kc] * (q * q);
                }
            }
            if (i < CV_TM) xs[c * CV_PX + i] = v;
        }
        for (int r = 0; r < CV_LW; r++) {
            int e = li + 256 * r;
            int i = e / CV_TK;
            int c = e % CV_TK;
            int k = k0 + c;
            int h = h0 + i;
            float u = 0.0f;
            if (i < CV_TN && h < heads && k < kk) u = w[h * kk + k];
            if (i < CV_TN) ws[c * CV_PW + i] = u;
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (int c = 0; c < CV_TK; c++) {
            float a[CV_RM];
            float b[CV_RN];
            CV_UNROLL
            for (int j = 0; j < CV_RM; j++) a[j] = xs[c * CV_PX + ty + 16 * j];
            CV_UNROLL
            for (int l = 0; l < CV_RN; l++) b[l] = ws[c * CV_PW + tx + 16 * l];
            CV_UNROLL
            for (int j = 0; j < CV_RM; j++) {
                CV_UNROLL
                for (int l = 0; l < CV_RN; l++) acc[j * CV_RN + l] = fma(a[j], b[l], acc[j * CV_RN + l]);
            }
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
    }
    CV_UNROLL
    for (int j = 0; j < CV_RM; j++) {
        int t = t0 + ty + 16 * j;
        CV_UNROLL
        for (int l = 0; l < CV_RN; l++) {
            int h = h0 + tx + 16 * l;
            int row = t * om + oa + h / pw;
            if (t < n && h < heads && row >= 0 && row < orows) {
                float v = acc[j * CV_RN + l];
                if ((flags & 4) != 0) v = v + bias[h];
                int o = row * ostride + h % pw;
                if ((flags & 2) != 0) v = res[o] + v;
                out[o] = v;
            }
        }
    }
}
