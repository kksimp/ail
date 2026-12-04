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
// The RMSNorm folded into the jobs after the next product (`STEP_FOLD`, issue 2147). `gemv_s_fold` wrote the norm's input as
// `half(x * w * kp)`, so the product's output is `k / kp` times the normed one, `k = 1 / sqrt(mean square of x + eps)`. Every
// SIMD group of the consumer finds `k` from the residual `x` (`dim` floats) in the same order, so all agree; thread 0 stores the
// power of two nearest `k` for the next token's producer (the other slot of `fk`).
static inline float fold_scale(
    device const float *x,
    device float *fk,
    int dim,
    int eps_bits,
    int kidx,
    int pos,
    uint i,
    uint lane) {
    float ss = 0.0f;
    for (int j = int(lane); j < dim; j += 32) ss = fma(x[j], x[j], ss);
    ss = simd_sum(ss);
    float k = 1.0f / sqrt(ss / float(dim) + as_type<float>(eps_bits));
    float kp = fk[2 * kidx + (pos & 1)];
    if (i == 0) fk[2 * kidx + 1 - (pos & 1)] = exp2(rint(log2(k)));
    return k / kp;
}

// `rope_qkv_pf32` with the q, k and v products scaled by `fold_scale` first (before the bias). Buffers: 0 qkv, 1 cs, 2 sn, 3 kc,
// 4 vc, 5 bias, 6 posb, 7 x, 8 fk. Constants: 9 hd, 10 nh, 11 w, 12 has_bias, 13 count (the rotation pairs), 14 dim, 15 eps_bits,
// 16 kidx. The grid is `count` rounded up to whole SIMD groups.
kernel void rope_fold(
    device float *qkv [[buffer(0)]],
    device const float *cs [[buffer(1)]],
    device const float *sn [[buffer(2)]],
    device ushort *kc [[buffer(3)]],
    device ushort *vc [[buffer(4)]],
    device const float *bias [[buffer(5)]],
    device const int *posb [[buffer(6)]],
    device const float *x [[buffer(7)]],
    device float *fk [[buffer(8)]],
    constant int &hd [[buffer(9)]],
    constant int &nh [[buffer(10)]],
    constant int &w [[buffer(11)]],
    constant int &has_bias [[buffer(12)]],
    constant int &count [[buffer(13)]],
    constant int &dim [[buffer(14)]],
    constant int &eps_bits [[buffer(15)]],
    constant int &kidx [[buffer(16)]],
    uint i [[thread_position_in_grid]],
    uint lane [[thread_index_in_simdgroup]]) {
    int pos = posb[0];
    float s = fold_scale(x, fk, dim, eps_bits, kidx, pos, i, lane);
    if (int(i) >= count) return;
    int half_ = hd / 2;
    int h = int(i) / half_;
    int j = int(i) % half_;
    int b = h * hd;
    float a = s * qkv[b + j];
    float c = s * qkv[b + j + half_];
    if (has_bias != 0) {
        a = a + bias[b + j];
        c = c + bias[b + j + half_];
    }
    float r0 = a * cs[j] - c * sn[j];
    float r1 = c * cs[j] + a * sn[j];
    if (h < nh) {
        qkv[b + j] = r0;
        qkv[b + j + half_] = r1;
    } else {
        int kb = b - nh * hd;
        float v0 = s * qkv[b + w + j];
        float v1 = s * qkv[b + w + j + half_];
        if (has_bias != 0) {
            v0 = v0 + bias[b + w + j];
            v1 = v1 + bias[b + w + j + half_];
        }
        kc[pos * w + kb + j] = as_type<ushort>(half(r0));
        kc[pos * w + kb + j + half_] = as_type<ushort>(half(r1));
        vc[pos * w + kb + j] = as_type<ushort>(half(v0));
        vc[pos * w + kb + j + half_] = as_type<ushort>(half(v1));
    }
}

// `swiglu_h` with the stacked gate and up product scaled by `fold_scale` first. Buffers: 0 gu, 1 out, 2 x, 3 fk, 4 posb.
// Constants: 5 n, 6 dim, 7 eps_bits, 8 kidx. The grid is `n` rounded up to whole SIMD groups.
kernel void swiglu_fold(
    device const float *gu [[buffer(0)]],
    device half *out [[buffer(1)]],
    device const float *x [[buffer(2)]],
    device float *fk [[buffer(3)]],
    device const int *posb [[buffer(4)]],
    constant int &n [[buffer(5)]],
    constant int &dim [[buffer(6)]],
    constant int &eps_bits [[buffer(7)]],
    constant int &kidx [[buffer(8)]],
    uint i [[thread_position_in_grid]],
    uint lane [[thread_index_in_simdgroup]]) {
    float s = fold_scale(x, fk, dim, eps_bits, kidx, posb[0], i, lane);
    if (int(i) >= n) return;
    float g = s * gu[i];
    out[i] = half(g / (1.0f + exp(-g)) * (s * gu[uint(n) + i]));
}
#endif
