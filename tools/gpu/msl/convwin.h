// std.gpu.66 (std.gpu.conv): the windowed f32 product of 1-D convs; std/gpu/conv.ail holds it as CONV_MSL
// (tools/gpu/gen_conv_msl.py). Tested as C++ by tools/gpu/test_convwin.sh.
#include <metal_stdlib>
using namespace metal;
#define CV_TM 64
#define CV_TN 64
#define CV_TK 16
#define CV_PX (CV_TM + 4)
#define CV_PW (CV_TN + 4)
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
    float acc[16];
    for (int i = 0; i < 16; i++) acc[i] = 0.0f;
    for (int k0 = 0; k0 < kk; k0 += CV_TK) {
        for (int r = 0; r < 4; r++) {
            int e = li + 256 * r;
            int i = e / CV_TK;
            int c = e % CV_TK;
            int k = k0 + c;
            int t = t0 + i;
            float v = 0.0f;
            if (t < n && k < kk) {
                int kc = k % ch;
                int at = xbase + t * step + (k / ch) * rj + kc;
                v = x[at];
                if ((flags & 1) != 0) {
                    float q = sin(sa[kc] * v);
                    v = v + sib[kc] * (q * q);
                }
            }
            xs[c * CV_PX + i] = v;
            int h = h0 + i;
            float u = 0.0f;
            if (h < heads && k < kk) u = w[h * kk + k];
            ws[c * CV_PW + i] = u;
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (int c = 0; c < CV_TK; c++) {
            float a0 = xs[c * CV_PX + ty];
            float a1 = xs[c * CV_PX + ty + 16];
            float a2 = xs[c * CV_PX + ty + 32];
            float a3 = xs[c * CV_PX + ty + 48];
            float b0 = ws[c * CV_PW + tx];
            float b1 = ws[c * CV_PW + tx + 16];
            float b2 = ws[c * CV_PW + tx + 32];
            float b3 = ws[c * CV_PW + tx + 48];
            acc[0] = fma(a0, b0, acc[0]); acc[1] = fma(a0, b1, acc[1]); acc[2] = fma(a0, b2, acc[2]); acc[3] = fma(a0, b3, acc[3]);
            acc[4] = fma(a1, b0, acc[4]); acc[5] = fma(a1, b1, acc[5]); acc[6] = fma(a1, b2, acc[6]); acc[7] = fma(a1, b3, acc[7]);
            acc[8] = fma(a2, b0, acc[8]); acc[9] = fma(a2, b1, acc[9]); acc[10] = fma(a2, b2, acc[10]); acc[11] = fma(a2, b3, acc[11]);
            acc[12] = fma(a3, b0, acc[12]); acc[13] = fma(a3, b1, acc[13]); acc[14] = fma(a3, b2, acc[14]); acc[15] = fma(a3, b3, acc[15]);
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
    }
    for (int j = 0; j < 4; j++) {
        int t = t0 + ty + 16 * j;
        if (t >= n) continue;
        for (int l = 0; l < 4; l++) {
            int h = h0 + tx + 16 * l;
            int row = t * om + oa + h / pw;
            if (h >= heads || row < 0 || row >= orows) continue;
            float v = acc[j * 4 + l];
            if ((flags & 4) != 0) v = v + bias[h];
            int o = row * ostride + h % pw;
            if ((flags & 2) != 0) v = res[o] + v;
            out[o] = v;
        }
    }
}
