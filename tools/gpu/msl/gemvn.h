// `attn_sum_h` with 128-bit loads (ADR 1456 follow-up): a thread's blocks are contiguous (`f * nbm` apart between threads), so it
// reads them four at a time and adds them in the same order, one at a time: the bits of `attn_sum_h`. `nbm` and `maxn` are
// multiples of 4 (the caller checks).
#ifdef __METAL_VERSION__
kernel void attn_sum_h4(
    device const float *sc [[buffer(0)]],
    device half *out [[buffer(1)]],
    constant int &n [[buffer(2)]],
    constant int &hd [[buffer(3)]],
    constant int &maxn [[buffer(4)]],
    uint i [[thread_position_in_grid]]) {
    int nbm = (maxn + 15) / 16;
    int f = int(i) % hd;
    int h = int(i) / hd;
    device const float4 *s4 = (device const float4 *)(sc + h * (maxn + hd * nbm) + maxn + f * nbm);
    float o = 0.0f;
    int nb = (n + 15) / 16;
    int j = 0;
    for (; j + 4 <= nb; j += 4) {
        float4 v = s4[j / 4];
        o = o + v.x;
        o = o + v.y;
        o = o + v.z;
        o = o + v.w;
    }
    device const float *s = (device const float *)s4;
    for (; j < nb; j++) o = o + s[j];
    out[i] = half(o);
}
#endif

// The first largest of x[0..n) (`argmax_f32` of ops32.h, the same index for finite numbers): one threadgroup of 1024. A thread
// keeps its best value in a register (the loads do not wait on the compares) and reads four numbers at a time; the threads'
// bests are merged by SIMD-group shuffles and then across the SIMD groups, the larger value winning and the smaller index on
// ties. `x` is 16-byte aligned.
#ifdef __METAL_VERSION__
static inline void argmax_take(thread float &bv, thread int &bi, float v, int i) {
    if (v > bv || (v == bv && i < bi)) {
        bv = v;
        bi = i;
    }
}

kernel void argmax_h(
    device const float *x [[buffer(0)]],
    device int *out [[buffer(1)]],
    constant int &n [[buffer(2)]],
    uint lid [[thread_position_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    threadgroup float tv[32];
    threadgroup int ti[32];
    float bv = -INFINITY;
    int bi = 0x7fffffff;
    device const float4 *x4 = (device const float4 *)x;
    int n4 = n / 4;
    for (int c = int(lid); c < n4; c += 1024) {
        float4 v = x4[c];
        argmax_take(bv, bi, v.x, 4 * c);
        argmax_take(bv, bi, v.y, 4 * c + 1);
        argmax_take(bv, bi, v.z, 4 * c + 2);
        argmax_take(bv, bi, v.w, 4 * c + 3);
    }
    if (int(lid) < n - 4 * n4) argmax_take(bv, bi, x[4 * n4 + int(lid)], 4 * n4 + int(lid));
    for (ushort d = 16; d > 0; d /= 2) {
        float ov = simd_shuffle_down(bv, d);
        int oi = simd_shuffle_down(bi, d);
        argmax_take(bv, bi, ov, oi);
    }
    if (lane == 0) {
        tv[sg] = bv;
        ti[sg] = bi;
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (sg == 0) {
        bv = tv[lane];
        bi = ti[lane];
        for (ushort d = 16; d > 0; d /= 2) {
            float ov = simd_shuffle_down(bv, d);
            int oi = simd_shuffle_down(bi, d);
            argmax_take(bv, bi, ov, oi);
        }
        if (lane == 0) out[0] = bi == 0x7fffffff ? 0 : bi;
    }
}
#endif
