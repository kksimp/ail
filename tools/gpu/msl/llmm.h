// llama.cpp's batched product `kernel_mul_mm` for Q4_K by `f32` tokens (ggml/src/ggml-metal/kernels/mul_mm.metal and
// dequantize.h at b12359, MIT licence, Copyright (c) 2023-2026 The ggml authors), to time it beside `gemm_mx` with the same buffers,
// compiler settings and device (tools/gpu/layer/llmm.ail); std.gpu does not use it. Changed: one matrix (no batch dimensions),
// threadgroup memory declared here, rows a multiple of 64, tokens of 32, columns of 256 (no bounds checks on the input or output).
// LL_MATH as gemmx.h's MX_MATH.
#include <metal_stdlib>
#include <metal_simdgroup_matrix>
using namespace metal;
#if LL_MATH == 1
#pragma METAL fp math_mode(relaxed)
#pragma METAL fp contract(fast)
#elif LL_MATH == 2
#pragma METAL fp math_mode(fast)
#pragma METAL fp contract(fast)
#endif
#define FOR_UNROLL(x) _Pragma("clang loop unroll(full)") for (x)

struct block_q4_K {
    half d;
    half dmin;
    uchar scales[12];
    uchar qs[128];
};

static inline uchar2 get_scale_min_k4_just2(int j, int k, device const uchar *q) {
    return j < 4 ? uchar2{uchar(q[j + 0 + k] & 63), uchar(q[j + 4 + k] & 63)}
                 : uchar2{uchar((q[j + 4 + k] & 0xF) | ((q[j - 4 + k] & 0xc0) >> 2)),
                          uchar((q[j + 4 + k] >> 4) | ((q[j - 0 + k] & 0xc0) >> 2))};
}

static void dequantize_q4_K(device const block_q4_K *xb, short il, thread half4x4 &reg) {
    device const uchar *q = xb->qs;
    short is = (il / 4) * 2;
    q = q + (il / 4) * 32 + 16 * (il & 1);
    il = il & 3;
    const uchar2 sc = get_scale_min_k4_just2(is, il / 2, xb->scales);
    const float d = il < 2 ? xb->d : xb->d / 16.h;
    const float min = xb->dmin;
    const float dl = d * sc[0];
    const float ml = min * sc[1];
    const ushort mask = il < 2 ? 0x0F : 0xF0;
    for (int i = 0; i < 16; ++i) {
        reg[i / 4][i % 4] = dl * (q[i] & mask) - ml;
    }
}

kernel void ll_mul_mm(
    device const char *src0 [[buffer(0)]],
    device const char *src1 [[buffer(1)]],
    device float *dst [[buffer(2)]],
    constant int &ne0 [[buffer(3)]],
    constant int &ne00 [[buffer(4)]],
    constant int &ne1 [[buffer(5)]],
    uint tgp [[threadgroup_position_in_grid]],
    ushort tiitg [[thread_index_in_threadgroup]],
    ushort sgitg [[simdgroup_index_in_threadgroup]]) {
    threadgroup half sa[64 * 32];
    threadgroup half sb[32 * 32];
    const short nl = 16;
    const int ntt = ne1 / 32;
#if LL_ROWS_FIRST
    const int r0 = int(tgp) % (ne0 / 64) * 64;
    const int r1 = int(tgp) / (ne0 / 64) * 32;
#else
    const int r0 = int(tgp) / ntt * 64;
    const int r1 = int(tgp) % ntt * 32;
#endif
    const short lr0 = short(tiitg) / 2;
    const short lr1 = short(tiitg) / 4;
    const short il0 = tiitg % 2;
    short il = il0;
    device const block_q4_K *x = (device const block_q4_K *)(src0 + ulong(ne00 / 256 * 144) * ulong(r0 + lr0));
    const short iy = 8 * (tiitg % 4);
    device const float *y = (device const float *)(src1 + ulong(4 * ne00) * ulong(r1 + lr1) + 4 * iy);
    simdgroup_half8x8 ma[4];
    simdgroup_half8x8 mb[2];
    simdgroup_float8x8 mc[8];
    for (short i = 0; i < 8; i++) mc[i] = make_filled_simdgroup_matrix<float, 8>(0.f);
    for (int loop_k = 0; loop_k < ne00; loop_k += 32) {
        half4x4 temp_a;
        dequantize_q4_K(x, il, temp_a);
        threadgroup_barrier(mem_flags::mem_threadgroup);
        FOR_UNROLL(short i = 0; i < 16; i++) {
            const short sx = 2 * il0 + i / 8;
            const short sy = (tiitg / 2) / 8;
            const short lx = (tiitg / 2) % 8;
            const short ly = i % 8;
            const short ib = 8 * sx + sy;
            *(sa + 64 * ib + 8 * ly + lx) = temp_a[i / 4][i % 4];
        }
        {
            const short sx = (tiitg % 4);
            const short sy = (tiitg / 4) / 8;
            const short ly = (tiitg / 4) % 8;
            const short ib = 4 * sx + sy;
            *(threadgroup half2x4 *)(sb + 64 * ib + 8 * ly) = (half2x4)(*((device float2x4 *)y));
        }
        il = (il + 2 < nl) ? il + 2 : il % 2;
        x = (il < 2) ? x + 1 : x;
        y += 32;
        threadgroup_barrier(mem_flags::mem_threadgroup);
        threadgroup const half *lsma = (sa + 4 * 64 * (sgitg % 2));
        threadgroup const half *lsmb = (sb + 2 * 64 * (sgitg / 2));
        FOR_UNROLL(short ik = 0; ik < 4; ik++) {
            simdgroup_barrier(mem_flags::mem_none);
            FOR_UNROLL(short i = 0; i < 4; i++) simdgroup_load(ma[i], lsma + 64 * i, 8, 0, false);
            simdgroup_barrier(mem_flags::mem_none);
            FOR_UNROLL(short i = 0; i < 2; i++) simdgroup_load(mb[i], lsmb + 64 * i, 8, 0, false);
            simdgroup_barrier(mem_flags::mem_none);
            FOR_UNROLL(short i = 0; i < 8; i++) simdgroup_multiply_accumulate(mc[i], mb[i / 4], ma[i % 4], mc[i]);
            lsma += 8 * 64;
            lsmb += 4 * 64;
        }
    }
    device float *C = dst + (r0 + 32 * (sgitg & 1)) + ulong(r1 + 16 * (sgitg >> 1)) * ulong(ne0);
    for (short i = 0; i < 8; i++) simdgroup_store(mc[i], C + 8 * (i % 4) + ulong(8 * ne0) * ulong(i / 4), ne0, 0, false);
}
