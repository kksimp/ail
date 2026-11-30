// The preamble of the f32 decode profile's MSL (std.gpu.25): the Metal headers, no fused multiply-add, the names the C++ shim
// of tools/gpu/test_ops32.cpp also defines. Included once (guarded) by fold32.h and ops32.h.
#ifndef PRE32_H
#define PRE32_H
#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#pragma METAL fp contract(off)
#define OPS_ARGS uint i [[thread_position_in_grid]], uint lid [[thread_position_in_threadgroup]], uint gid [[threadgroup_position_in_grid]]
#define SF_THREAD thread
static inline float f32_sqrt(float x) { return precise::sqrt(x); }
#else
#ifndef OPS_ARGS
#define OPS_ARGS uint i, uint lid, uint gid
#endif
#define SF_THREAD
static inline float f32_sqrt(float x) { return precise::sqrt(x); }
#endif
#ifdef __METAL_VERSION__
#define TG threadgroup
#else
#define TG
#endif
#endif
