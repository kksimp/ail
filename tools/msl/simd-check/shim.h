// A C++ stand-in for the Metal the MSL emitter's SIMD-group kernels use (tools/msl/simd-check/run.sh): each SIMD group is
// `w` threads, and every simd_* call is an exchange behind a barrier, so the lanes move in step as on the GPU. It is not
// Metal: it checks the kernels' indexing, lane order and sums, not Metal compilation.
#pragma once
#include <barrier>
#include <cstdint>
#include <cstring>
typedef uint8_t uchar; typedef uint16_t ushort; typedef uint32_t uint; typedef uint64_t ulong; typedef _Float16 half;
#define device
#define constant
#define kernel
namespace metal {}
struct uint2 { uint x, y; };
template <class T, class U> inline T as_type(U v) { static_assert(sizeof(T) == sizeof(U), "size"); T t; memcpy(&t, &v, sizeof(T)); return t; }
inline long min(long a, long b) { return a < b ? a : b; }
inline long max(long a, long b) { return a > b ? a : b; }
inline uint min(uint a, uint b) { return a < b ? a : b; }

struct Group { int w; std::barrier<>* bar; unsigned char slot[32][8]; };
inline thread_local Group* sg = nullptr;
inline thread_local uint sg_lane = 0;

template <class T> inline T sg_from(T v, uint src) {
    memcpy(sg->slot[sg_lane], &v, sizeof(T));
    sg->bar->arrive_and_wait();
    T r; memcpy(&r, sg->slot[src < (uint)sg->w ? src : 0], sizeof(T));
    sg->bar->arrive_and_wait();
    return r;
}
template <class F> inline uint sg_fold(uint v, F f, bool before_me) {
    memcpy(sg->slot[sg_lane], &v, sizeof(uint));
    sg->bar->arrive_and_wait();
    uint acc = 0; bool first = true;
    int end = before_me ? (int)sg_lane : sg->w;
    for (int i = 0; i < end; i++) { uint x; memcpy(&x, sg->slot[i], sizeof(uint)); acc = first ? x : f(acc, x); first = false; }
    sg->bar->arrive_and_wait();
    return acc;
}
template <class T> inline T simd_shuffle(T v, ushort i) { return sg_from(v, i); }
inline uint simd_sum(uint v) { return sg_fold(v, [](uint a, uint b) { return a + b; }, false); }
inline uint simd_prefix_exclusive_sum(uint v) { return sg_fold(v, [](uint a, uint b) { return a + b; }, true); }
inline uint simd_min(uint v) { return sg_fold(v, [](uint a, uint b) { return a < b ? a : b; }, false); }
inline bool simd_all(bool v) { return sg_fold(v ? 1u : 0u, [](uint a, uint b) { return a & b; }, false) != 0; }
