#!/usr/bin/env python3
"""Writes u4i8_variants.ail: the MSL of the variants below as string constants (run from the repository root, then `./ail fmt tools/gpu/mm/u4i8_variants.ail`)."""
import pathlib
here = pathlib.Path(__file__).resolve().parent

HEAD = """#include <metal_stdlib>
#include <metal_simdgroup_matrix>
using namespace metal;
"""

# Arguments of every kernel: buffers w, xt (words, lane fastest), out; constants rb, g, r0, groups, rows, tw.
ARGS = """device const uchar* w [[buffer(0)]], device const uint* xt [[buffer(1)]], device int* out [[buffer(2)]], constant int& rb [[buffer(3)]], constant int& g [[buffer(4)]], constant int& r0 [[buffer(5)]], constant int& groups [[buffer(6)]], constant int& rows [[buffer(7)]], constant int& tw [[buffer(8)]]"""

# The kernel the layer's product uses for several lanes (std.gpu.9 `u4i8_rowsw`, RPT 2, 16-bit products), with two probes:
# FLOOR 1 reads the weights and does not multiply; SAMEROW 1 multiplies and reads one row's weights again and again.
ROWSW = HEAD + """
#ifndef FLOOR
#define FLOOR 0
#endif
#ifndef SAMEROW
#define SAMEROW 0
#endif
#define RPT 2
static int chunk(uint4 wv, uint4 xl, uint4 xh) {
#if FLOOR
    return int(wv.x ^ wv.y ^ wv.z ^ wv.w);
#else
    uint4 wl = wv & 0x0F0F0F0Fu;
    uint4 wh = (wv >> 4) & 0x0F0F0F0Fu;
    short4 s = short4(as_type<uchar4>(wl.x)) * short4(as_type<char4>(xl.x)) + short4(as_type<uchar4>(wh.x)) * short4(as_type<char4>(xh.x));
    s += short4(as_type<uchar4>(wl.y)) * short4(as_type<char4>(xl.y)) + short4(as_type<uchar4>(wh.y)) * short4(as_type<char4>(xh.y));
    s += short4(as_type<uchar4>(wl.z)) * short4(as_type<char4>(xl.z)) + short4(as_type<uchar4>(wh.z)) * short4(as_type<char4>(xh.z));
    s += short4(as_type<uchar4>(wl.w)) * short4(as_type<char4>(xl.w)) + short4(as_type<uchar4>(wh.w)) * short4(as_type<char4>(xh.w));
    return int(s.x) + int(s.y) + int(s.z) + int(s.w);
#endif
}
kernel void rowsw(""" + ARGS + """, uint i [[thread_position_in_grid]]) {
    uint lane = i % uint(tw);
    uint j = i / uint(tw);
    uint group = j % uint(groups);
    uint row0 = (j / uint(groups)) * RPT;
    uint xl = (group * 2u * uint(g)) / 4u;
    uint xh = xl + uint(g) / 4u;
    int acc[RPT];
    device const uchar* wr[RPT];
    for (uint r = 0; r < RPT; r++) {
        acc[r] = 0;
        uint rr = SAMEROW ? 0u : min(row0 + r, uint(rows) - 1u);
        wr[r] = w + ulong(rr + uint(r0)) * ulong(rb) + ulong(group) * ulong(g);
    }
    for (uint k = 0; k < uint(g) / 16u; k++) {
        uint c = k * 4u;
        uint4 lo = uint4(xt[(xl + c) * uint(tw) + lane], xt[(xl + c + 1u) * uint(tw) + lane], xt[(xl + c + 2u) * uint(tw) + lane], xt[(xl + c + 3u) * uint(tw) + lane]);
        uint4 hi = uint4(xt[(xh + c) * uint(tw) + lane], xt[(xh + c + 1u) * uint(tw) + lane], xt[(xh + c + 2u) * uint(tw) + lane], xt[(xh + c + 3u) * uint(tw) + lane]);
        for (uint r = 0; r < RPT; r++)
            acc[r] += chunk(((device const uint4*)wr[r])[k], lo, hi);
    }
    for (uint r = 0; r < RPT; r++)
        if (row0 + r < uint(rows))
            out[((row0 + r) * uint(groups) + group) * uint(tw) + lane] = acc[r];
}
"""

# One SIMD group an 8-row tile, the groups in turn: the nibbles of 8 rows of a group go to threadgroup memory as `T` (half or
# float), the activations of the group's columns too (lanes `tw` to 7 stay zero), and the matrix unit multiplies the 8 x 2g tile
# by the 2g x 8 one into a float tile: 8 rows by 8 lanes. Every product is under 2048 and a group's sum under 2^24, so the
# float sums are the exact integers. A threadgroup is 32 threads.
MMA = HEAD + """
#ifndef TT
#define TT half
#endif
kernel void mma(""" + ARGS + """, uint tid [[thread_index_in_threadgroup]], uint tile [[threadgroup_position_in_grid]]) {
    threadgroup TT A[8 * 128];
    threadgroup TT B[128 * 8];
    threadgroup float D[64];
    uint G = uint(g);
    uint K = 2u * G;
    for (uint e = tid; e < K * 8u; e += 32u) B[e] = TT(0);
    simdgroup_barrier(mem_flags::mem_threadgroup);
    for (uint group = 0; group < uint(groups); group++) {
        for (uint e = tid; e < 8u * (G / 4u); e += 32u) {
            uint row = e / (G / 4u);
            uint wi = e % (G / 4u);
            uint rr = min(tile * 8u + row, uint(rows) - 1u);
            uint wv = ((device const uint*)(w + ulong(rr + uint(r0)) * ulong(rb) + ulong(group) * ulong(G)))[wi];
            for (uint c = 0; c < 4u; c++) {
                A[row * K + wi * 4u + c] = TT((wv >> (8u * c)) & 15u);
                A[row * K + G + wi * 4u + c] = TT((wv >> (8u * c + 4u)) & 15u);
            }
        }
        for (uint e = tid; e < (K / 4u) * uint(tw); e += 32u) {
            uint j = e / uint(tw);
            uint lane = e % uint(tw);
            char4 xv = as_type<char4>(xt[((group * 2u * G) / 4u + j) * uint(tw) + lane]);
            for (uint c = 0; c < 4u; c++) B[(j * 4u + c) * 8u + lane] = TT(xv[c]);
        }
        simdgroup_barrier(mem_flags::mem_threadgroup);
        simdgroup_float8x8 acc = make_filled_simdgroup_matrix<float, 8, 8>(0.0f);
        for (uint kb = 0; kb < K; kb += 8u) {
            simdgroup_matrix<TT, 8, 8> a;
            simdgroup_matrix<TT, 8, 8> b;
            simdgroup_load(a, A + kb, K);
            simdgroup_load(b, B + kb * 8u, 8);
            simdgroup_multiply_accumulate(acc, a, b, acc);
        }
        simdgroup_store(acc, D, 8);
        simdgroup_barrier(mem_flags::mem_threadgroup);
        for (uint e = tid; e < 8u * uint(tw); e += 32u) {
            uint row = e / uint(tw);
            uint lane = e % uint(tw);
            uint r = tile * 8u + row;
            if (r < uint(rows))
                out[(r * uint(groups) + group) * uint(tw) + lane] = int(D[row * 8u + lane]);
        }
        simdgroup_barrier(mem_flags::mem_threadgroup);
    }
}
"""

def lit(t):
    return t.replace("\\", "\\\\").replace('"', '\\"').replace("{", "\\{").replace("\n", "\\n")

body = (here / "u4i8_variants.head.ail").read_text()
out = body + f'\nROWSW_MSL := "{lit(ROWSW)}"\nMMA_MSL := "{lit(MMA)}"\n'
(here / "u4i8_variants.ail").write_text(out)
