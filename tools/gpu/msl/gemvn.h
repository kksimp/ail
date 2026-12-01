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

// The whole attention of one head in one threadgroup of 512 (float mode, half-precision activations; the GPU's own order of the
// sums, not the bits of the four-job plan): the scores of the `n` positions (each thread a whole dot product, the query in
// threadgroup memory), their maximum, the exponentials and their sum, then the values weighted by them, `512 / hd` partitions of
// the positions a dimension, added and divided by the sum. Replaces the scores, softmax, blocks and sum jobs: three dispatches
// fewer a layer. `n` at most 2048, `hd` divides 512 and is a multiple of 4.
#ifdef __METAL_VERSION__
kernel void attn_one_h(
    device const float *qkv [[buffer(0)]],
    device const ushort *kc [[buffer(1)]],
    device const ushort *vc [[buffer(2)]],
    device half *out [[buffer(3)]],
    constant int &n [[buffer(4)]],
    constant int &nkv [[buffer(5)]],
    constant int &rep [[buffer(6)]],
    constant int &hd [[buffer(7)]],
    constant int &scale_bits [[buffer(8)]],
    uint h [[threadgroup_position_in_grid]],
    uint lid [[thread_position_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    threadgroup float4 qs[128];
    threadgroup float sc[2048];
    threadgroup float red[16];
    threadgroup float acc[512];
    int kvh = int(h) / rep;
    int hd4 = hd / 4;
    device const float4 *q4 = (device const float4 *)(qkv + int(h) * hd);
    if (int(lid) < hd4) qs[lid] = q4[lid];
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float scale = as_type<float>(scale_bits);
    float mx = -INFINITY;
    for (int t = int(lid); t < n; t += 512) {
        device const half4 *kp = (device const half4 *)(kc + (t * nkv + kvh) * hd);
        float4 d4 = float4(0.0f);
        for (int j = 0; j < hd4; j++) d4 = fma(float4(kp[j]), qs[j], d4);
        float d = ((d4.x + d4.y) + (d4.z + d4.w)) * scale;
        sc[t] = d;
        mx = max(mx, d);
    }
    mx = simd_max(mx);
    if (lane == 0) red[sg] = mx;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    mx = red[0];
    for (int i = 1; i < 16; i++) mx = max(mx, red[i]);
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float s = 0.0f;
    for (int t = int(lid); t < n; t += 512) {
        float e = exp(sc[t] - mx);
        sc[t] = e;
        s += e;
    }
    s = simd_sum(s);
    if (lane == 0) red[sg] = s;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float tot = 0.0f;
    for (int i = 0; i < 16; i++) tot += red[i];
    int parts = 512 / hd;
    int d = int(lid) % hd;
    int p = int(lid) / hd;
    float o = 0.0f;
    device const ushort *vp = vc + kvh * hd + d;
    for (int t = p; t < n; t += parts) o = fma(sc[t], float(as_type<half>(vp[t * nkv * hd])), o);
    acc[lid] = o;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (int(lid) < hd) {
        float r = 0.0f;
        for (int k = 0; k < parts; k++) r += acc[k * hd + int(lid)];
        out[int(h) * hd + int(lid)] = half(r / tot);
    }
}
#endif

// `attn_one_h` with RoPE (`rope_qkv_f32` of layer32.h) in front, for the float mode: the threadgroup of head h rotates its query
// into threadgroup memory, and the new key and value at `n - 1` from `qkv` (rounded to half, as the caches hold them), which it
// uses at that position instead of reading the caches; the threadgroup of the first query head of each key head writes them to the
// caches for the later tokens. Replaces the RoPE job too. Same limits as `attn_one_h`.
#ifdef __METAL_VERSION__
kernel void attn_one_rope_h(
    device const float *qkv [[buffer(0)]],
    device ushort *kc [[buffer(1)]],
    device ushort *vc [[buffer(2)]],
    device half *out [[buffer(3)]],
    device const float *cs [[buffer(4)]],
    device const float *sn [[buffer(5)]],
    device const float *bias [[buffer(6)]],
    constant int &n [[buffer(7)]],
    constant int &nkv [[buffer(8)]],
    constant int &rep [[buffer(9)]],
    constant int &hd [[buffer(10)]],
    constant int &scale_bits [[buffer(11)]],
    constant int &nh [[buffer(12)]],
    constant int &has_bias [[buffer(13)]],
    uint h [[threadgroup_position_in_grid]],
    uint lid [[thread_position_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    threadgroup float4 qs[128];
    threadgroup float kn[512];
    threadgroup float vn[512];
    threadgroup float sc[2048];
    threadgroup float red[16];
    threadgroup float acc[512];
    int kvh = int(h) / rep;
    int hd4 = hd / 4;
    int half_ = hd / 2;
    int w = nkv * hd;
    int pos = n - 1;
    threadgroup float *qf = (threadgroup float *)qs;
    if (int(lid) < half_) {
        int j = int(lid);
        int b = int(h) * hd;
        float a = qkv[b + j];
        float c = qkv[b + j + half_];
        if (has_bias != 0) {
            a = a + bias[b + j];
            c = c + bias[b + j + half_];
        }
        qf[j] = a * cs[j] - c * sn[j];
        qf[j + half_] = c * cs[j] + a * sn[j];
        int kb = nh * hd + kvh * hd;
        float ka = qkv[kb + j];
        float kd = qkv[kb + j + half_];
        float v0 = qkv[kb + w + j];
        float v1 = qkv[kb + w + j + half_];
        if (has_bias != 0) {
            ka = ka + bias[kb + j];
            kd = kd + bias[kb + j + half_];
            v0 = v0 + bias[kb + w + j];
            v1 = v1 + bias[kb + w + j + half_];
        }
        half k0 = half(ka * cs[j] - kd * sn[j]);
        half k1 = half(kd * cs[j] + ka * sn[j]);
        half h0 = half(v0);
        half h1 = half(v1);
        kn[j] = float(k0);
        kn[j + half_] = float(k1);
        vn[j] = float(h0);
        vn[j + half_] = float(h1);
        if (int(h) % rep == 0) {
            int o = pos * w + kvh * hd + j;
            kc[o] = as_type<ushort>(k0);
            kc[o + half_] = as_type<ushort>(k1);
            vc[o] = as_type<ushort>(h0);
            vc[o + half_] = as_type<ushort>(h1);
        }
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float scale = as_type<float>(scale_bits);
    float mx = -INFINITY;
    for (int t = int(lid); t < n; t += 512) {
        float4 d4 = float4(0.0f);
        if (t == pos) {
            threadgroup const float4 *k4 = (threadgroup const float4 *)kn;
            for (int j = 0; j < hd4; j++) d4 = fma(k4[j], qs[j], d4);
        } else {
            device const half4 *kp = (device const half4 *)(kc + (t * nkv + kvh) * hd);
            for (int j = 0; j < hd4; j++) d4 = fma(float4(kp[j]), qs[j], d4);
        }
        float d = ((d4.x + d4.y) + (d4.z + d4.w)) * scale;
        sc[t] = d;
        mx = max(mx, d);
    }
    mx = simd_max(mx);
    if (lane == 0) red[sg] = mx;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    mx = red[0];
    for (int i = 1; i < 16; i++) mx = max(mx, red[i]);
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float s = 0.0f;
    for (int t = int(lid); t < n; t += 512) {
        float e = exp(sc[t] - mx);
        sc[t] = e;
        s += e;
    }
    s = simd_sum(s);
    if (lane == 0) red[sg] = s;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float tot = 0.0f;
    for (int i = 0; i < 16; i++) tot += red[i];
    int parts = 512 / hd;
    int d = int(lid) % hd;
    int p = int(lid) / hd;
    float o = 0.0f;
    device const ushort *vp = vc + kvh * hd + d;
    for (int t = p; t < pos; t += parts) o = fma(sc[t], float(as_type<half>(vp[t * nkv * hd])), o);
    if (pos % parts == p) o = fma(sc[pos], vn[d], o);
    acc[lid] = o;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (int(lid) < hd) {
        float r = 0.0f;
        for (int k = 0; k < parts; k++) r += acc[k * hd + int(lid)];
        out[int(h) * hd + int(lid)] = half(r / tot);
    }
}
#endif
