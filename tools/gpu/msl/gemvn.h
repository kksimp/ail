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
static inline void attn_one_body(
    device const float *qkv,
    device const ushort *kc,
    device const ushort *vc,
    device half *out,
    int n,
    int nkv,
    int rep,
    int hd,
    int scale_bits,
    uint h,
    uint lid,
    uint sg,
    uint lane,
    threadgroup float4 *qs,
    threadgroup float *sc,
    threadgroup float *red,
    threadgroup float *acc) {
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
    attn_one_body(qkv, kc, vc, out, n, nkv, rep, hd, scale_bits, h, lid, sg, lane, qs, sc, red, acc);
}

// `attn_one_h` with the number of positions read from `posb[1]` (std.gpu.50, ADR 1460), for a command buffer that does not
// depend on the position. Buffers 0 to 3 as `attn_one_h`, 4 `posb`; constants 5 nkv, 6 rep, 7 hd, 8 the scale's bits.
kernel void attn_one_hp(
    device const float *qkv [[buffer(0)]],
    device const ushort *kc [[buffer(1)]],
    device const ushort *vc [[buffer(2)]],
    device half *out [[buffer(3)]],
    device const int *posb [[buffer(4)]],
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
    attn_one_body(qkv, kc, vc, out, posb[1], nkv, rep, hd, scale_bits, h, lid, sg, lane, qs, sc, red, acc);
}

// A head's attention in the short-run shape (float mode, half-precision activations; ADR 1462): the scores a SIMD group a
// position, a lane one `half4` of the key against its `float4` of the query in a register and `simd_sum`; the values a thread
// four dimensions (`half4` loads, consecutive threads consecutive dimensions) over `512 / (hd / 4)` partitions of the positions.
// One threadgroup of 512 a head, as `attn_one_h`; `hd / 4` at most 32 and dividing 512; `n` at most 2048. The sums are in another
// order than `attn_one_h`'s.
template <typename O4>
static inline void attn_two_body(
    device const float *qkv,
    device const ushort *kc,
    device const ushort *vc,
    device O4 *out,
    int n,
    int nkv,
    int rep,
    int hd,
    int scale_bits,
    uint h,
    uint lid,
    uint sg,
    uint lane,
    threadgroup float *sc,
    threadgroup float *red,
    threadgroup float4 *acc,
    int mbase = 1 << 30,
    uint2 mask = uint2(0u)) {
    int kvh = int(h) / rep;
    int hd4 = hd / 4;
    device const float4 *q4 = (device const float4 *)(qkv + int(h) * hd);
    float4 qr = int(lane) < hd4 ? q4[lane] : float4(0.0f);
    float scale = as_type<float>(scale_bits);
    device const half4 *k4 = (device const half4 *)kc;
    float mx = -INFINITY;
    for (int t = int(sg); t < n; t += 16) {
        float4 kv = int(lane) < hd4 ? float4(k4[(t * nkv + kvh) * hd4 + int(lane)]) : float4(0.0f);
        float d = simd_sum(dot(kv, qr)) * scale;
        // a tree pass (issue 2146): position `mbase + b` counts only where bit `b` of the token's mask is set
        if (t >= mbase) {
            int b = t - mbase;
            uint on = b < 32 ? (mask.x >> b) & 1u : (mask.y >> (b - 32)) & 1u;
            if (on == 0u) d = -INFINITY;
        }
        if (lane == 0u) sc[t] = d;
        mx = max(mx, d);
    }
    if (lane == 0u) red[sg] = mx;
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
    if (lane == 0u) red[sg] = s;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float tot = 0.0f;
    for (int i = 0; i < 16; i++) tot += red[i];
    int parts = 512 / hd4;
    int d4 = int(lid) % hd4;
    int p = int(lid) / hd4;
    device const half4 *v4 = (device const half4 *)vc + kvh * hd4 + d4;
    float4 o = float4(0.0f);
    for (int t = p; t < n; t += parts) o = fma(sc[t], float4(v4[t * nkv * hd4]), o);
    acc[lid] = o;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (int(lid) < hd4) {
        float4 r = float4(0.0f);
        for (int k = 0; k < parts; k++) r += acc[k * hd4 + int(lid)];
        out[int(h) * hd4 + int(lid)] = O4(r / tot);
    }
}

// Buffers and constants as `attn_one_h`.
kernel void attn_two_h(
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
    threadgroup float sc[2048];
    threadgroup float red[16];
    threadgroup float4 acc[512];
    attn_two_body(qkv, kc, vc, (device half4 *)out, n, nkv, rep, hd, scale_bits, h, lid, sg, lane, sc, red, acc);
}

// Buffers and constants as `attn_one_hp` (`n` from `posb[1]`).
kernel void attn_two_hp(
    device const float *qkv [[buffer(0)]],
    device const ushort *kc [[buffer(1)]],
    device const ushort *vc [[buffer(2)]],
    device half *out [[buffer(3)]],
    device const int *posb [[buffer(4)]],
    constant int &nkv [[buffer(5)]],
    constant int &rep [[buffer(6)]],
    constant int &hd [[buffer(7)]],
    constant int &scale_bits [[buffer(8)]],
    uint h [[threadgroup_position_in_grid]],
    uint lid [[thread_position_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    threadgroup float sc[2048];
    threadgroup float red[16];
    threadgroup float4 acc[512];
    attn_two_body(qkv, kc, vc, (device half4 *)out, posb[1], nkv, rep, hd, scale_bits, h, lid, sg, lane, sc, red, acc);
}

// `attn_two_hp` with the token's RoPE and cache write in it (std.gpu.62): head `h` turns its own query and, from the raw `qkv`, the
// key it reads, by the tables `cs` and `sn` (pairs as `rope_qkv_body`'s `flags`, which also says whether `bias` is added first);
// the first head of each key head writes that key and value to the caches. The token's own row is read from the threadgroup, as
// halves, so the numbers are those of the two jobs. `hd` a multiple of 8, at most 128; else as `attn_two_hp`.
kernel void attn_rope_hp(
    device const float *qkv [[buffer(0)]],
    device half4 *kc [[buffer(1)]],
    device half4 *vc [[buffer(2)]],
    device half4 *out [[buffer(3)]],
    device const int *posb [[buffer(4)]],
    device const float *cs [[buffer(5)]],
    device const float *sn [[buffer(6)]],
    device const float *bias [[buffer(7)]],
    constant int &nkv [[buffer(8)]],
    constant int &rep [[buffer(9)]],
    constant int &hd [[buffer(10)]],
    constant int &scale_bits [[buffer(11)]],
    constant int &flags [[buffer(12)]],
    uint hi [[threadgroup_position_in_grid]],
    uint tid [[thread_position_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint li [[thread_index_in_simdgroup]]) {
    threadgroup float sc[2048];
    threadgroup float red[16];
    threadgroup float4 acc[512];
    threadgroup float row[3 * 128];
    int h = int(hi), lid = int(tid), lane = int(li), own = posb[0], n = own + 1;
    int kvh = h / rep, hd4 = hd / 4, half_ = hd / 2, nh = nkv * rep;
    bool has_bias = (flags & 1) != 0, pairs = (flags & 2) != 0;
    // a thread a pair of the query (`lid` below hd / 2) or of the key and the value (the next hd / 2)
    if (lid < hd) {
        int j = lid % half_, key = lid / half_;
        int p0 = pairs ? 2 * j : j, p1 = pairs ? 2 * j + 1 : j + half_;
        int b = key == 0 ? h * hd : (nh + kvh) * hd;
        float a = qkv[b + p0], c = qkv[b + p1];
        if (has_bias) {
            a = a + bias[b + p0];
            c = c + bias[b + p1];
        }
        float r0 = a * cs[j] - c * sn[j], r1 = c * cs[j] + a * sn[j];
        if (key == 0) {
            row[p0] = r0;
            row[p1] = r1;
        } else {
            int v = b + nkv * hd;
            float v0 = qkv[v + p0], v1 = qkv[v + p1];
            if (has_bias) {
                v0 = v0 + bias[v + p0];
                v1 = v1 + bias[v + p1];
            }
            row[hd + p0] = float(half(r0));
            row[hd + p1] = float(half(r1));
            row[2 * hd + p0] = float(half(v0));
            row[2 * hd + p1] = float(half(v1));
        }
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (h % rep == 0 && lid < hd4) {
        int at = (own * nkv + kvh) * hd4 + lid;
        kc[at] = half4(float4(row[hd + 4 * lid], row[hd + 4 * lid + 1], row[hd + 4 * lid + 2], row[hd + 4 * lid + 3]));
        vc[at] = half4(float4(row[2 * hd + 4 * lid], row[2 * hd + 4 * lid + 1], row[2 * hd + 4 * lid + 2], row[2 * hd + 4 * lid + 3]));
    }
    float4 qr = lane < hd4 ? float4(row[4 * lane], row[4 * lane + 1], row[4 * lane + 2], row[4 * lane + 3]) : float4(0.0f);
    float scale = as_type<float>(scale_bits);
    float mx = -INFINITY;
    for (int t = int(sg); t < n; t += 16) {
        float4 kv = float4(0.0f);
        if (lane < hd4) {
            if (t == own) kv = float4(row[hd + 4 * lane], row[hd + 4 * lane + 1], row[hd + 4 * lane + 2], row[hd + 4 * lane + 3]);
            else kv = float4(kc[(t * nkv + kvh) * hd4 + lane]);
        }
        float d = simd_sum(dot(kv, qr)) * scale;
        if (lane == 0) sc[t] = d;
        mx = max(mx, d);
    }
    if (lane == 0) red[sg] = mx;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    mx = red[0];
    for (int i = 1; i < 16; i++) mx = max(mx, red[i]);
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float s = 0.0f;
    for (int t = lid; t < n; t += 512) {
        float e = exp(sc[t] - mx);
        sc[t] = e;
        s += e;
    }
    s = simd_sum(s);
    if (lane == 0) red[sg] = s;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float tot = 0.0f;
    for (int i = 0; i < 16; i++) tot += red[i];
    int parts = 512 / hd4, d4 = lid % hd4, p = lid / hd4;
    device const half4 *v4 = vc + kvh * hd4 + d4;
    float4 o = float4(0.0f);
    for (int t = p; t < own; t += parts) o = fma(sc[t], float4(v4[t * nkv * hd4]), o);
    if (own % parts == p)
        o = fma(sc[own], float4(row[2 * hd + 4 * d4], row[2 * hd + 4 * d4 + 1], row[2 * hd + 4 * d4 + 2], row[2 * hd + 4 * d4 + 3]), o);
    acc[lid] = o;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (lid < hd4) {
        float4 r = float4(0.0f);
        for (int k = 0; k < parts; k++) r += acc[k * hd4 + lid];
        out[h * hd4 + lid] = half4(r / tot);
    }
}

// A head's attention split over `AS_NC` threadgroups (issue 2147, the long-cache step): threadgroup `g` makes head `g / AS_NC` over
// the positions `c, c + AS_NC, c + 2 * AS_NC, ...` below `n` (`c = g % AS_NC`), so every threadgroup has work at any position and
// the grid does not depend on it; a SIMD group a position for the scores as `attn_two_body`. It writes its largest score, the sum
// of its exponentials and its unnormalised `hd` sums to `part + (h * AS_NC + c) * (hd + 4)`; `attn_merge_h` adds the parts. 256
// threads; `hd / 4` at most 32 and dividing 256; `n / AS_NC` at most 256.
#ifndef AS_NC
#define AS_NC 16
#endif
// The body of part `c` of `nc` of head `h` (the query at `qkv + h * hd`), written to `pp` (`hd + 4` floats); `mbase` and `mask`
// as `attn_two_body`'s (a tree pass, ADR 1552). `n / nc` at most 256.
static inline void attn_split_body(
    device const float *qkv,
    device const ushort *kc,
    device const ushort *vc,
    device float *pp,
    int n,
    int nkv,
    int rep,
    int hd,
    int scale_bits,
    int h,
    int c,
    int nc,
    uint lid,
    uint sg,
    uint lane,
    threadgroup float *sc,
    threadgroup float *red,
    threadgroup float4 *acc,
    int mbase = 1 << 30,
    uint2 mask = uint2(0u)) {
    int kvh = h / rep;
    int hd4 = hd / 4;
    device const float4 *q4 = (device const float4 *)(qkv + h * hd);
    float4 qr = int(lane) < hd4 ? q4[lane] : float4(0.0f);
    float scale = as_type<float>(scale_bits);
    device const half4 *k4 = (device const half4 *)kc;
    // this threadgroup's positions: c + nc * i for i < m
    int m = n > c ? (n - c + nc - 1) / nc : 0;
    float mx = -INFINITY;
    for (int i = int(sg); i < m; i += 8) {
        int t = c + nc * i;
        float4 kv = int(lane) < hd4 ? float4(k4[(t * nkv + kvh) * hd4 + int(lane)]) : float4(0.0f);
        float d = simd_sum(dot(kv, qr)) * scale;
        // a tree pass: as `attn_two_body`
        if (t >= mbase) {
            int b = t - mbase;
            uint on = b < 32 ? (mask.x >> b) & 1u : (mask.y >> (b - 32)) & 1u;
            if (on == 0u) d = -INFINITY;
        }
        if (lane == 0u) sc[i] = d;
        mx = max(mx, d);
    }
    if (lane == 0u) red[sg] = mx;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    mx = red[0];
    for (int i = 1; i < 8; i++) mx = max(mx, red[i]);
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float s = 0.0f;
    for (int i = int(lid); i < m; i += 256) {
        // a part whose every position is masked has no largest score: its weights are 0
        float e = mx == -INFINITY ? 0.0f : exp(sc[i] - mx);
        sc[i] = e;
        s += e;
    }
    s = simd_sum(s);
    if (lane == 0u) red[sg] = s;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float tot = 0.0f;
    for (int i = 0; i < 8; i++) tot += red[i];
    int parts = 256 / hd4;
    int d4 = int(lid) % hd4;
    int p = int(lid) / hd4;
    device const half4 *v4 = (device const half4 *)vc + kvh * hd4 + d4;
    float4 o = float4(0.0f);
    for (int i = p; i < m; i += parts) o = fma(sc[i], float4(v4[(c + nc * i) * nkv * hd4]), o);
    acc[lid] = o;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (int(lid) < hd4) {
        float4 r = float4(0.0f);
        for (int k = 0; k < parts; k++) r += acc[k * hd4 + int(lid)];
        ((device float4 *)(pp + 4))[lid] = r;
    }
    if (lid == 0u) {
        pp[0] = m > 0 ? mx : -INFINITY;
        pp[1] = tot;
    }
}

// Buffers: 0 qkv, 1 k cache, 2 v cache, 3 the parts. Constants: 4 n, 5 nkv, 6 rep, 7 hd, 8 scale_bits.
kernel void attn_split_h(
    device const float *qkv [[buffer(0)]],
    device const ushort *kc [[buffer(1)]],
    device const ushort *vc [[buffer(2)]],
    device float *part [[buffer(3)]],
    constant int &n [[buffer(4)]],
    constant int &nkv [[buffer(5)]],
    constant int &rep [[buffer(6)]],
    constant int &hd [[buffer(7)]],
    constant int &scale_bits [[buffer(8)]],
    uint g [[threadgroup_position_in_grid]],
    uint lid [[thread_position_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    threadgroup float sc[256];
    threadgroup float red[8];
    threadgroup float4 acc[256];
    attn_split_body(
        qkv, kc, vc, part + ulong(g) * ulong(hd + 4), n, nkv, rep, hd, scale_bits, int(g) / AS_NC, int(g) % AS_NC, AS_NC, lid, sg,
        lane, sc, red, acc);
}

// As `attn_split_h` with `n` from `posb[1]` (`STEP_AHEAD`).
kernel void attn_split_hp(
    device const float *qkv [[buffer(0)]],
    device const ushort *kc [[buffer(1)]],
    device const ushort *vc [[buffer(2)]],
    device float *part [[buffer(3)]],
    device const int *posb [[buffer(4)]],
    constant int &nkv [[buffer(5)]],
    constant int &rep [[buffer(6)]],
    constant int &hd [[buffer(7)]],
    constant int &scale_bits [[buffer(8)]],
    uint g [[threadgroup_position_in_grid]],
    uint lid [[thread_position_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    threadgroup float sc[256];
    threadgroup float red[8];
    threadgroup float4 acc[256];
    attn_split_body(
        qkv, kc, vc, part + ulong(g) * ulong(hd + 4), posb[1], nkv, rep, hd, scale_bits, int(g) / AS_NC, int(g) % AS_NC, AS_NC, lid, sg,
        lane, sc, red, acc);
}

// The `nc` parts at `pp` (`hd + 4` floats each) of one head added (`hd / 4` threads, `lid` below `hd / 4`): the sum over the parts
// of each part's sums times `exp(its largest - the largest)`, over the same sum of the parts' exponentials, to `out[lid]`.
template <typename O4>
static inline void attn_merge_body(device const float *pp, device O4 *out, int nc, int hd, uint lid) {
    float mx = -INFINITY;
    for (int c = 0; c < nc; c++) mx = max(mx, pp[c * (hd + 4)]);
    float tot = 0.0f;
    float4 o = float4(0.0f);
    for (int c = 0; c < nc; c++) {
        device const float *pc = pp + c * (hd + 4);
        float f = pc[0] == -INFINITY ? 0.0f : exp(pc[0] - mx);
        tot = fma(pc[1], f, tot);
        o = fma(((device const float4 *)(pc + 4))[lid], float4(f), o);
    }
    out[lid] = O4(o / tot);
}

// The parts of `attn_split_h` added: head `h` (threadgroup `h`, `hd / 4` threads) is the sum over its `AS_NC` parts of each part's
// sums times `exp(its largest - the largest)`, over the same sum of the parts' exponentials; `half` out as `attn_two_h`.
kernel void attn_merge_h(
    device const float *part [[buffer(0)]],
    device half *out [[buffer(1)]],
    constant int &hd [[buffer(2)]],
    uint h [[threadgroup_position_in_grid]],
    uint lid [[thread_position_in_threadgroup]]) {
    int hd4 = hd / 4;
    if (int(lid) >= hd4) return;
    attn_merge_body(
        part + ulong(int(h) * AS_NC) * ulong(hd + 4), (device half4 *)(out + ulong(h) * ulong(hd)), AS_NC, hd, lid);
}

// The attention of the `ntok` tokens of a prefill batch in the same shape (std.gpu.55, ADR 1468): threadgroup g is head
// `g % nh` of token `g / nh`, which is at position `pos0 + g / nh` and sees the positions up to its own; its query at
// `qkv + t * qstride` (rows of a batch's stacked product), its output, f32, at `out + t * nh * hd`. The caches hold the
// batch's keys and values already. The numbers are those of `attn_two_h` for each token.
kernel void attn_two_tok(
    device const float *qkv [[buffer(0)]],
    device const ushort *kc [[buffer(1)]],
    device const ushort *vc [[buffer(2)]],
    device float *out [[buffer(3)]],
    constant int &pos0 [[buffer(4)]],
    constant int &nkv [[buffer(5)]],
    constant int &rep [[buffer(6)]],
    constant int &hd [[buffer(7)]],
    constant int &scale_bits [[buffer(8)]],
    constant int &nh [[buffer(9)]],
    constant int &qstride [[buffer(10)]],
    uint g [[threadgroup_position_in_grid]],
    uint lid [[thread_position_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    threadgroup float sc[2048];
    threadgroup float red[16];
    threadgroup float4 acc[512];
    int t = int(g) / nh;
    uint h = uint(int(g) % nh);
    device float4 *o = (device float4 *)(out + ulong(t) * ulong(nh * hd));
    attn_two_body(qkv + ulong(t) * ulong(qstride), kc, vc, o, pos0 + t + 1, nkv, rep, hd, scale_bits, h, lid, sg, lane, sc, red, acc);
}

// The attention of a tree pass (std.gpu.51, issue 2146): `attn_two_tok` where token `t` sees the positions below `pos0` and,
// of the batch's slots `pos0 ..`, only those whose bit is set in its mask (`masks[t]`, bits 0 to 31 then 32 to 63: its
// ancestors and itself). A masked position's weight is 0.
kernel void attn_tree_tok(
    device const float *qkv [[buffer(0)]],
    device const ushort *kc [[buffer(1)]],
    device const ushort *vc [[buffer(2)]],
    device float *out [[buffer(3)]],
    device const uint2 *masks [[buffer(4)]],
    constant int &pos0 [[buffer(5)]],
    constant int &nkv [[buffer(6)]],
    constant int &rep [[buffer(7)]],
    constant int &hd [[buffer(8)]],
    constant int &scale_bits [[buffer(9)]],
    constant int &nh [[buffer(10)]],
    constant int &qstride [[buffer(11)]],
    uint g [[threadgroup_position_in_grid]],
    uint lid [[thread_position_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    threadgroup float sc[2048];
    threadgroup float red[16];
    threadgroup float4 acc[512];
    int t = int(g) / nh;
    uint h = uint(int(g) % nh);
    device float4 *o = (device float4 *)(out + ulong(t) * ulong(nh * hd));
    attn_two_body(qkv + ulong(t) * ulong(qstride), kc, vc, o, pos0 + t + 1, nkv, rep, hd, scale_bits, h, lid, sg, lane, sc, red, acc, pos0, masks[t]);
}

// The attention of a prefill batch past the 2048 positions of `attn_two_tok` (std.gpu.55, ADR 1552): `attn_split_h`'s shape
// for each token and head, `nc` parts a head. Threadgroup `g` (256 threads) is part `g % nc` of head `g / nc % nh` of token
// `g / nc / nh`, which is at position `pos0 + g / nc / nh` and sees the positions up to its own; its query at
// `qkv + t * qstride`, its part at `part + g * (hd + 4)`; `attn_merge_tok` adds the parts. `nc` at least `n / 256` for every
// token's `n`; with `nc` 16 a token's parts are those of `attn_split_h` at its position.
kernel void attn_split_tok(
    device const float *qkv [[buffer(0)]],
    device const ushort *kc [[buffer(1)]],
    device const ushort *vc [[buffer(2)]],
    device float *part [[buffer(3)]],
    constant int &pos0 [[buffer(4)]],
    constant int &nkv [[buffer(5)]],
    constant int &rep [[buffer(6)]],
    constant int &hd [[buffer(7)]],
    constant int &scale_bits [[buffer(8)]],
    constant int &nh [[buffer(9)]],
    constant int &qstride [[buffer(10)]],
    constant int &nc [[buffer(11)]],
    uint g [[threadgroup_position_in_grid]],
    uint lid [[thread_position_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    threadgroup float sc[256];
    threadgroup float red[8];
    threadgroup float4 acc[256];
    int th = int(g) / nc;
    int t = th / nh;
    attn_split_body(
        qkv + ulong(t) * ulong(qstride), kc, vc, part + ulong(g) * ulong(hd + 4), pos0 + t + 1, nkv, rep, hd, scale_bits, th % nh,
        int(g) % nc, nc, lid, sg, lane, sc, red, acc);
}

// `attn_split_tok` for a tree pass (std.gpu.51, ADR 1552): token `t`'s mask of the batch's slots as `attn_tree_tok`'s.
kernel void attn_split_tree_tok(
    device const float *qkv [[buffer(0)]],
    device const ushort *kc [[buffer(1)]],
    device const ushort *vc [[buffer(2)]],
    device float *part [[buffer(3)]],
    device const uint2 *masks [[buffer(4)]],
    constant int &pos0 [[buffer(5)]],
    constant int &nkv [[buffer(6)]],
    constant int &rep [[buffer(7)]],
    constant int &hd [[buffer(8)]],
    constant int &scale_bits [[buffer(9)]],
    constant int &nh [[buffer(10)]],
    constant int &qstride [[buffer(11)]],
    constant int &nc [[buffer(12)]],
    uint g [[threadgroup_position_in_grid]],
    uint lid [[thread_position_in_threadgroup]],
    uint sg [[simdgroup_index_in_threadgroup]],
    uint lane [[thread_index_in_simdgroup]]) {
    threadgroup float sc[256];
    threadgroup float red[8];
    threadgroup float4 acc[256];
    int th = int(g) / nc;
    int t = th / nh;
    attn_split_body(
        qkv + ulong(t) * ulong(qstride), kc, vc, part + ulong(g) * ulong(hd + 4), pos0 + t + 1, nkv, rep, hd, scale_bits, th % nh,
        int(g) % nc, nc, lid, sg, lane, sc, red, acc, pos0, masks[t]);
}

// The parts of `attn_split_tok` added (ADR 1552): threadgroup `g` (`hd / 4` threads at most 32) is head `g % nh` of token
// `g / nh`, its `nc` parts at `part + g * nc * (hd + 4)`, its output, f32 as `attn_two_tok`'s, at `out + g * hd`.
kernel void attn_merge_tok(
    device const float *part [[buffer(0)]],
    device float *out [[buffer(1)]],
    constant int &hd [[buffer(2)]],
    constant int &nc [[buffer(3)]],
    uint g [[threadgroup_position_in_grid]],
    uint lid [[thread_position_in_threadgroup]]) {
    int hd4 = hd / 4;
    if (int(lid) >= hd4) return;
    attn_merge_body(part + ulong(g) * ulong(nc) * ulong(hd + 4), (device float4 *)(out + ulong(g) * ulong(hd)), nc, hd, lid);
}

// Rows of `rl` halves from `from` to `to` (std.gpu.51, issue 2146): row `tb + k` of `to` takes row `fb + idx[k]` of `from` where
// `fix`, else row `fb + k`, for `k < n`. Moves the keys and values of a tree pass's accepted branch into place, through a
// buffer of its own as the rows may overlap.
kernel void kv_pick(
    device const ushort *from [[buffer(0)]],
    device ushort *to [[buffer(1)]],
    device const int *idx [[buffer(2)]],
    constant int &rl [[buffer(3)]],
    constant int &fb [[buffer(4)]],
    constant int &tb [[buffer(5)]],
    constant int &fix [[buffer(6)]],
    constant int &n [[buffer(7)]],
    uint e [[thread_position_in_grid]]) {
    int k = int(e) / rl;
    if (k >= n) return;
    int j = int(e) % rl;
    int fr = fb + (fix != 0 ? idx[k] : k);
    to[ulong(tb + k) * ulong(rl) + ulong(j)] = from[ulong(fr) * ulong(rl) + ulong(j)];
}
#endif
