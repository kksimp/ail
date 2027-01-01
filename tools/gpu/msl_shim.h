// Enough of Metal's language to run the tile kernels of msl/tile.h as C++ (test_dense.cpp, test_conv2d.cpp). A threadgroup is
// threads that meet at every `threadgroup_barrier`; a SIMD group is 32 of them, each lane holding two numbers of an 8 x 8
// matrix (row `coord_m()`, columns `coord_n()` and the next), Apple's layout, as in test_gemmx.cpp.
#include <algorithm>
#include <barrier>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <thread>
#include <vector>
#ifdef SHIM_FIBERS
#include <functional>
#include <ucontext.h>
#endif
typedef unsigned int uint;
typedef unsigned short ushort;
typedef _Float16 half;
#define kernel
#define device
#define constant const
#define threadgroup
template <class T, class U> static T as_type(U u) { T t; static_assert(sizeof(T) == sizeof(U), "size"); memcpy(&t, &u, sizeof t); return t; }
template <class T> struct V2 {
    T x, y;
    V2() {}
    V2(T a, T b) : x(a), y(b) {}
    template <class U> explicit V2(V2<U> o) : x(T(o.x)), y(T(o.y)) {}
};
template <class T> struct V4 {
    T x, y, z, w;
    V4() {}
    explicit V4(T a) : x(a), y(a), z(a), w(a) {}
    V4(T a, T b, T c, T d) : x(a), y(b), z(c), w(d) {}
    template <class U> explicit V4(V4<U> o) : x(T(o.x)), y(T(o.y)), z(T(o.z)), w(T(o.w)) {}
};
typedef V2<float> float2;
typedef V4<float> float4;
typedef V4<half> half4;
typedef V4<uint> uint4;
typedef V4<ushort> ushort4;
typedef V2<half> half2;
typedef V2<uint> uint2;
typedef V2<int> int2;
typedef V2<ushort> ushort2;
typedef float2 packed_float2;
typedef ushort2 packed_ushort2;
typedef float4 packed_float4;
typedef ushort4 packed_ushort4;
[[maybe_unused]] static float4 operator-(float4 a, float4 b) { return float4(a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w); }
[[maybe_unused]] static uint4 operator&(uint4 a, uint4 b) { return uint4(a.x & b.x, a.y & b.y, a.z & b.z, a.w & b.w); }
[[maybe_unused]] static uint2 operator<<(uint2 a, uint b) { return uint2(a.x << b, a.y << b); }
static uint4 operator<<(uint4 a, uint b) { return uint4(a.x << b, a.y << b, a.z << b, a.w << b); }
struct ulong2 {
    unsigned long x, y;
    ulong2(unsigned long a, unsigned long b) : x(a), y(b) {}
};
using std::exp;
using std::fabs;
using std::fma;
using std::max;
using std::min;
namespace mem_flags { enum { mem_none = 0, mem_threadgroup = 1, mem_device = 2 }; }

// With SHIM_FIBERS the threads of a threadgroup are fibers of one thread, which switch at a barrier: many times faster than
// 128 system threads for kernels with many barriers.
#ifdef SHIM_FIBERS
static void fiber_yield();
struct Barrier {
    int n, count = 0, turn = 0;
    explicit Barrier(int k) : n(k) {}
    void arrive_and_wait() {
        int t = turn;
        if (++count == n) {
            count = 0;
            turn++;
        } else {
            while (turn == t) fiber_yield();
        }
    }
};
#else
typedef std::barrier<> Barrier;
#endif
static Barrier *tgbar;
static Barrier *sgbar[16];
static float xa[4][64], xb[4][64];
thread_local int my_sg, my_lane;
static void threadgroup_barrier(int) { tgbar->arrive_and_wait(); }
[[maybe_unused]] static void simdgroup_barrier(int) { sgbar[my_sg]->arrive_and_wait(); }
static float lanes[16][32];
[[maybe_unused]] static float simd_sum(float v) {
    lanes[my_sg][my_lane] = v;
    sgbar[my_sg]->arrive_and_wait();
    float s = 0.0f;
    for (float l : lanes[my_sg]) s += l;
    sgbar[my_sg]->arrive_and_wait();
    return s;
}
[[maybe_unused]] static int simd_sum(int v) { return int(simd_sum(float(v))); } // below 2^24
[[maybe_unused]] static float dot(float4 a, float4 b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
static int coord_m() { int l = my_lane, q = l / 4; return (q & 4) + (l / 2) % 4; }
static int coord_n() { int l = my_lane, q = l / 4; return (q & 2) * 2 + (l % 2) * 2; }

template <class T> struct SgMat {
    V2<T> e;
    SgMat() {}
    explicit SgMat(T d) {
        int m = coord_m(), n = coord_n();
        e.x = m == n ? d : T(0);
        e.y = m == n + 1 ? d : T(0);
    }
    V2<T> &thread_elements() { return e; }
};
typedef SgMat<float> simdgroup_float8x8;
typedef SgMat<half> simdgroup_half8x8;
template <class T> static void simdgroup_load(SgMat<T> &m, const T *src, long ld, ulong2 o = ulong2(0, 0), bool tr = false) {
    int r = coord_m(), c = coord_n();
    m.e.x = tr ? src[(o.y + c) * ld + o.x + r] : src[(o.y + r) * ld + o.x + c];
    m.e.y = tr ? src[(o.y + c + 1) * ld + o.x + r] : src[(o.y + r) * ld + o.x + c + 1];
}
template <class T> static void simdgroup_store(const SgMat<T> &m, T *dst, long ld) {
    int r = coord_m(), c = coord_n();
    dst[r * ld + c] = m.e.x;
    dst[r * ld + c + 1] = m.e.y;
}
template <class A, class B> static void simdgroup_multiply_accumulate(SgMat<float> &d, const A &a, const B &b, const SgMat<float> &c) {
    int s = my_sg, m = coord_m(), n = coord_n();
    xa[s][m * 8 + n] = float(a.e.x);
    xa[s][m * 8 + n + 1] = float(a.e.y);
    xb[s][m * 8 + n] = float(b.e.x);
    xb[s][m * 8 + n + 1] = float(b.e.y);
    sgbar[s]->arrive_and_wait();
    float r[2] = {c.e.x, c.e.y};
    for (int j = 0; j < 2; j++)
        for (int k = 0; k < 8; k++) r[j] = std::fma(xa[s][m * 8 + k], xb[s][k * 8 + n + j], r[j]);
    sgbar[s]->arrive_and_wait();
    d.e = float2(r[0], r[1]);
}

// 16 x 16 cooperative matrices (std.gpu.61): every lane holds the whole matrix and stores its 32nd.
template <class T> struct Coop {
    T e[16][16];
    Coop() {}
    explicit Coop(T v) {
        for (auto &r : e)
            for (T &x : r) x = v;
    }
};
typedef Coop<half> coop_half16x16_a;
typedef Coop<half> coop_half16x16_b;
typedef Coop<float> coop_float16x16_acc;
// A half accumulator: on the tensor cores every step is rounded to half, here only the 16 steps' sum is.
struct coop_half16x16_acc : Coop<half> {
    using Coop<half>::Coop;
};
template <class T> [[maybe_unused]] static void coop_load(Coop<T> &m, const T *p, int ld, int cm) {
    for (int r = 0; r < 16; r++)
        for (int c = 0; c < 16; c++) m.e[r][c] = cm ? p[c * ld + r] : p[r * ld + c];
}
template <class T> [[maybe_unused]] static void coop_store(const Coop<T> &m, T *p, int ld, int cm) {
    for (int i = my_lane; i < 256; i += 32) p[cm ? i % 16 * ld + i / 16 : i / 16 * ld + i % 16] = m.e[i / 16][i % 16];
}
[[maybe_unused]] static void coop_multiply_accumulate(Coop<float> &d, const Coop<half> &a, const Coop<half> &b, const Coop<float> &c) {
    for (int i = 0; i < 16; i++)
        for (int j = 0; j < 16; j++) {
            float s = c.e[i][j];
            for (int k = 0; k < 16; k++) s = std::fma(float(a.e[i][k]), float(b.e[k][j]), s);
            d.e[i][j] = s;
        }
}
[[maybe_unused]] static void coop_multiply_accumulate(coop_half16x16_acc &d, const Coop<half> &a, const Coop<half> &b, const coop_half16x16_acc &c) {
    for (int i = 0; i < 16; i++)
        for (int j = 0; j < 16; j++) {
            float s = float(c.e[i][j]);
            for (int k = 0; k < 16; k++) s = std::fma(float(a.e[i][k]), float(b.e[k][j]), s);
            d.e[i][j] = half(s);
        }
}
[[maybe_unused]] static void coop_add(Coop<float> &d, const coop_half16x16_acc &h) {
    for (int i = 0; i < 16; i++)
        for (int j = 0; j < 16; j++) d.e[i][j] += float(h.e[i][j]);
}

#ifdef SHIM_FIBERS
static ucontext_t fiber_main, fiber_ctx[512];
static int fiber_at;
static std::function<void(int)> *fiber_job;
static bool fiber_done[512];
static void fiber_yield() {
    int me = fiber_at, sg = my_sg, lane = my_lane;
    swapcontext(&fiber_ctx[me], &fiber_main);
    my_sg = sg;
    my_lane = lane;
}
static void fiber_start(int tid) {
    my_sg = tid / 32;
    my_lane = tid % 32;
    (*fiber_job)(tid);
    fiber_done[tid] = true;
}
#endif

// Runs `groups` threadgroups of `nt` threads (512 at most) of `f(tg, tid, sg, lane)`.
template <class F> [[maybe_unused]] static void run_groups(int groups, F f, int nt = 128) {
    for (int tg = 0; tg < groups; tg++) {
        Barrier tb(nt), s0(32), s1(32), s2(32), s3(32), s4(32), s5(32), s6(32), s7(32), s8(32), s9(32), s10(32), s11(32), s12(32), s13(32), s14(32), s15(32);
        tgbar = &tb;
        Barrier *all[16] = {&s0, &s1, &s2, &s3, &s4, &s5, &s6, &s7, &s8, &s9, &s10, &s11, &s12, &s13, &s14, &s15};
        for (int s = 0; s < 16; s++) sgbar[s] = all[s];
#ifdef SHIM_FIBERS
        static std::vector<char> stacks(512 * 65536);
        std::function<void(int)> job = [&](int tid) { f(uint(tg), uint(tid), uint(tid / 32), uint(tid % 32)); };
        fiber_job = &job;
        for (int tid = 0; tid < nt; tid++) {
            fiber_done[tid] = false;
            getcontext(&fiber_ctx[tid]);
            fiber_ctx[tid].uc_stack.ss_sp = &stacks[size_t(tid) * 65536];
            fiber_ctx[tid].uc_stack.ss_size = 65536;
            fiber_ctx[tid].uc_link = &fiber_main;
            makecontext(&fiber_ctx[tid], (void (*)())fiber_start, 1, tid);
        }
        for (bool left = true; left;) {
            left = false;
            for (int tid = 0; tid < nt; tid++) {
                if (fiber_done[tid]) continue;
                left = true;
                fiber_at = tid;
                swapcontext(&fiber_main, &fiber_ctx[tid]);
            }
        }
        continue;
#endif
        std::vector<std::thread> th;
        for (int tid = 0; tid < nt; tid++)
            th.emplace_back([&, tid] {
                my_sg = tid / 32;
                my_lane = tid % 32;
                f(uint(tg), uint(tid), uint(tid / 32), uint(tid % 32));
            });
        for (auto &t : th) t.join();
    }
}
