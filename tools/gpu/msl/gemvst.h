// The stream form (gemvs.h, ADR 1459) for a small batch (issue 2144, std.gpu.55): an MLX 4-bit matrix (group 64, `rb` bytes a
// row, 16-bit scales and biases at `row * groups + g`) by `ST_NT` tokens of `x` (f32, token-major: token t's `2 * rb` numbers
// from `t * 2 * rb`), `out[t * ostride + obase + row]` the dot product, plus `bias[obase + row]` where `hasb`, plus
// `res[t * ostride + obase + row]` where `has_res`. Each weight is read and unpacked once for the batch, in the loads of
// `Decoder.step`'s product, so a small batch reads the weights at the step's speed; a token's sums are added in `gemv_s`'s order.
//
// Shape as gemv_s: a SIMD group makes `S_RPS` rows, a lane reads `S_LB` bytes of each of its rows an iteration, `S_KS` SIMD
// groups split the same rows, a threadgroup has `S_NSG` SIMD groups.
#ifndef GEMVST_H
#define GEMVST_H
#include <metal_stdlib>
using namespace metal;
#ifndef S_LB
#define S_LB 8
#endif
#ifndef S_RPS
#define S_RPS 4
#endif
#ifndef S_NSG
#define S_NSG 4
#endif
#ifndef S_KS
#define S_KS 1
#endif
#ifndef ST_NT
#define ST_NT 4
#endif
// ST_ONCE 1: each weight's number (scale times nibble plus bias) made once for the batch, then one multiply-add a token; 0: the
// step's sums (nibbles by x, then the group's scale and bias) a token
#ifndef ST_ONCE
#define ST_ONCE 0
#endif
// ST_UNROLL 1: the loops over tokens, rows and words unrolled in full, so the sums stay in registers
#if ST_UNROLL
#define ST_U _Pragma("clang loop unroll(full)")
#else
#define ST_U
#endif
#define S_W (S_LB / 4)
#if S_LB == 4
typedef uint st_vec;
#define ST_WORD(v, k) (v)
#elif S_LB == 8
typedef uint2 st_vec;
#define ST_WORD(v, k) (v)[k]
#else
typedef uint4 st_vec;
#define ST_WORD(v, k) (v)[k]
#endif

static inline float st_scale(ushort h, int sfmt) {
    return sfmt == 1 ? as_type<float>(uint(h) << 16) : float(as_type<half>(h));
}

// Buffers: 0 weights, 1 scales, 2 biases, 3 x (f32), 4 bias, 5 out, 6 res. Constants: 7 rows, 8 groups, 9 rb, 10 sfmt,
// 11 hasb, 12 has_res, 13 ostride, 14 obase.
kernel void gemv_st(
    device const uchar *w [[buffer(0)]],
    device const ushort *sc [[buffer(1)]],
    device const ushort *bi [[buffer(2)]],
    device const float *x [[buffer(3)]],
    device const float *bias [[buffer(4)]],
    device float *out [[buffer(5)]],
    device const float *res [[buffer(6)]],
    constant int &rows [[buffer(7)]],
    constant int &groups [[buffer(8)]],
    constant int &rb [[buffer(9)]],
    constant int &sfmt [[buffer(10)]],
    constant int &hasb [[buffer(11)]],
    constant int &has_res [[buffer(12)]],
    constant int &ostride [[buffer(13)]],
    constant int &obase [[buffer(14)]],
    uint tg [[threadgroup_position_in_grid]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    int set = int(sg) / S_KS;
    int ks = int(sg) % S_KS;
    int row0 = (int(tg) * (S_NSG / S_KS) + set) * S_RPS;
    int cols = 2 * rb;
    float part[ST_NT][S_RPS];
    ST_U
    for (int t = 0; t < ST_NT; t++)
        ST_U
        for (int r = 0; r < S_RPS; r++) part[t][r] = 0.0f;
    if (row0 < rows) {
        ulong rofs[S_RPS];
        int ridx[S_RPS];
        ST_U
        for (int r = 0; r < S_RPS; r++) {
            int row = row0 + r < rows ? row0 + r : rows - 1;
            rofs[r] = ulong(row) * ulong(rb);
            ridx[r] = row * groups;
        }
        for (int off = (ks * 32 + int(lane)) * S_LB; off < rb; off += 32 * S_KS * S_LB) {
            st_vec wv[S_RPS];
            float sv[S_RPS], bv[S_RPS];
            int g = off >> 5;
            ST_U
            for (int r = 0; r < S_RPS; r++) {
                wv[r] = *(device const st_vec *)(w + rofs[r] + ulong(off));
                sv[r] = st_scale(sc[ridx[r] + g], sfmt);
                bv[r] = st_scale(bi[ridx[r] + g], sfmt);
            }
#if ST_ONCE
            // each row's numbers made once for the batch (scale times nibble plus bias; the 16 or 32 columns of a lane's load lie
            // in one group), then a multiply-add a token
            float4 wl[S_RPS][S_W], wh[S_RPS][S_W];
            ST_U
            for (int r = 0; r < S_RPS; r++)
                ST_U
                for (int k = 0; k < S_W; k++) {
                    uint wd = ST_WORD(wv[r], k);
                    wl[r][k] = fma(float4(as_type<uchar4>(wd & 0x0F0F0F0Fu)), sv[r], bv[r]);
                    wh[r][k] = fma(float4(as_type<uchar4>((wd >> 4) & 0x0F0F0F0Fu)), sv[r], bv[r]);
                }
            ST_U
            for (int t = 0; t < ST_NT; t++) {
                device const float *xt = x + t * cols;
                ST_U
                for (int k = 0; k < S_W; k++) {
                    int c = 2 * off + 8 * k;
                    float4 u0 = *(device const float4 *)(xt + c);
                    float4 u1 = *(device const float4 *)(xt + c + 4);
                    float4 lo = float4(u0.x, u0.z, u1.x, u1.z);
                    float4 hi = float4(u0.y, u0.w, u1.y, u1.w);
                    ST_U
                    for (int r = 0; r < S_RPS; r++) part[t][r] += dot(wl[r][k], lo) + dot(wh[r][k], hi);
                }
            }
#else
            ST_U
            for (int t = 0; t < ST_NT; t++) {
                device const float *xt = x + t * cols;
                float d[S_RPS];
                ST_U
                for (int r = 0; r < S_RPS; r++) d[r] = 0.0f;
                float sumx = 0.0f;
                ST_U
                for (int k = 0; k < S_W; k++) {
                    // byte j holds the columns 2j (low nibble) and 2j + 1 (high); a word the 8 columns from `c`
                    int c = 2 * off + 8 * k;
                    float4 u0 = *(device const float4 *)(xt + c);
                    float4 u1 = *(device const float4 *)(xt + c + 4);
                    float4 lo = float4(u0.x, u0.z, u1.x, u1.z);
                    float4 hi = float4(u0.y, u0.w, u1.y, u1.w);
                    sumx += dot(lo + hi, float4(1.0f));
                    ST_U
                    for (int r = 0; r < S_RPS; r++) {
                        uint wd = ST_WORD(wv[r], k);
                        d[r] += dot(float4(as_type<uchar4>(wd & 0x0F0F0F0Fu)), lo)
                            + dot(float4(as_type<uchar4>((wd >> 4) & 0x0F0F0F0Fu)), hi);
                    }
                }
                ST_U
                for (int r = 0; r < S_RPS; r++) part[t][r] = fma(sv[r], d[r], fma(bv[r], sumx, part[t][r]));
            }
#endif
        }
    }
    ST_U
    for (int t = 0; t < ST_NT; t++)
        ST_U
        for (int r = 0; r < S_RPS; r++) part[t][r] = simd_sum(part[t][r]);
#if S_KS > 1
    threadgroup float red[S_NSG][ST_NT][S_RPS];
    if (lane == 0)
        ST_U
        for (int t = 0; t < ST_NT; t++)
            ST_U
            for (int r = 0; r < S_RPS; r++) red[sg][t][r] = part[t][r];
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (ks == 0 && lane == 0 && row0 < rows) {
        ST_U
        for (int t = 0; t < ST_NT; t++)
            ST_U
            for (int r = 0; r < S_RPS; r++) {
                float s = 0.0f;
                ST_U
                for (int k = 0; k < S_KS; k++) s += red[set * S_KS + k][t][r];
                part[t][r] = s;
            }
#else
    if (lane == 0 && row0 < rows) {
#endif
        ST_U
        for (int r = 0; r < S_RPS; r++) {
            int row = row0 + r;
            if (row >= rows) continue;
            float b = hasb != 0 ? bias[obase + row] : 0.0f;
            ST_U
            for (int t = 0; t < ST_NT; t++) {
                ulong o = ulong(t) * ulong(ostride) + ulong(obase + row);
                float v = part[t][r] + b;
                out[o] = has_res != 0 ? res[o] + v : v;
            }
        }
    }
}
#endif
