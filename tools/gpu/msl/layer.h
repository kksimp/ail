// Device ops a whole layer needs beside msl/ops.h (ADR 1353, std.gpu.17-19): the activation packing of a 4-bit
// product, and attention over a binary64 cache. Compiled after sf64.h and ops.h (OPS_ARGS, ops_f64, ops_halve16),
// as MSL and as C++ (tools/gpu/layer/replay.cpp). Every number is a binary64 bit pattern, every operation sf64.h's
// in the order of the CPU's expression, so the bits are the CPU's.

// ---- x.round().to_int() (type.num.9): the nearest integer, halves away from zero. |x| < 2^62.
static inline sf_i64 layer_round_i64(sf_u64 v) {
    sf_i64 t = sf_to_i64(v);
    sf_u64 d = sf_sub(v, sf_from_i64(t));
    if (sf_ge(d, SF_HALF)) return t + 1;
    if (sf_le(d, sf_neg(SF_HALF))) return t - 1;
    return t;
}

// ---- The inputs of a 4-bit product as integers (ail-llm's `pack_planes` and `group_sums`). One thread a group of
// `group` inputs (a multiple of 16):
//   sa = |x[0]| + |x[1]| + ... in order; s = sa > 0 ? sa / lim : 1; sx[g] = s; xi[j] = round(x[j] * (1 / s))
//   xs[g] = x[0] + x[1] + ... in order
//   xi = d0 + 256 * d1 + 65536 * d2, digits in -128..127: digit plane p is token p of `acts.block_i8(n)` (tw 4,
//   type.bytes.24), a group's even inputs first and its odd ones after them. Lane 3 is written 0.
kernel void pack_planes_f64(
    device const sf_u64 *x [[buffer(0)]],
    device uchar *xt [[buffer(1)]],
    device sf_u64 *sx [[buffer(2)]],
    device sf_u64 *xs [[buffer(3)]],
    constant int &group [[buffer(4)]],
    constant int &lim [[buffer(5)]],
    OPS_ARGS)
{
    int g0 = int(i) * group;
    sf_u64 sa = 0ul;
    sf_u64 sum = 0ul;
    for (int j = g0; j < g0 + group; j++) {
        sa = sf_add(sa, sf_abs(x[j]));
        sum = sf_add(sum, x[j]);
    }
    sf_u64 s = sf_gt(sa, 0ul) ? sf_div(sa, sf_from_i64(sf_i64(lim))) : SF_ONE;
    sf_u64 inv = sf_div(SF_ONE, s);
    sx[i] = s;
    xs[i] = sum;
    int half_ = group / 2;
    for (int j = 0; j < group; j++) {
        sf_i64 xi = layer_round_i64(sf_mul(x[g0 + j], inv));
        sf_i64 d0 = ((xi + 128) & 255) - 128;
        sf_i64 r1 = (xi - d0) >> 8;
        sf_i64 d1 = ((r1 + 128) & 255) - 128;
        sf_i64 d2 = (r1 - d1) >> 8;
        int c = g0 + (j % 2) * half_ + j / 2;
        int at = (c / 4) * 16 + c % 4;
        xt[at] = uchar(d0 & 255);
        xt[at + 4] = uchar(d1 & 255);
        xt[at + 8] = uchar(d2 & 255);
        xt[at + 12] = uchar(0);
    }
}

// ---- Appends a position to a binary64 KV cache: kc and vc hold `w` doubles a position, position-major.
kernel void kv_append_f64(
    device const sf_u64 *k [[buffer(0)]],
    device const sf_u64 *v [[buffer(1)]],
    device sf_u64 *kc [[buffer(2)]],
    device sf_u64 *vc [[buffer(3)]],
    constant int &pos [[buffer(4)]],
    constant int &w [[buffer(5)]],
    OPS_ARGS)
{
    kc[pos * w + int(i)] = k[i];
    vc[pos * w + int(i)] = v[i];
}

// ---- Attention with every thread of a wide threadgroup at work (std.gpu.18, std.gpu.19). One threadgroup of `tgw`
// threads a head (the job's threadgroup size, up to LAYER_TG_MAX). Measured on an M2, `attn_f16` of ops.h spent most of
// its time in one thread taking every `exp` in turn; here only what the CPU's order fixes is left to one thread: the
// sum of the weights (n additions). The maximum is the same number in any order (a tie of +0.0 and -0.0 gives the
// same `exp`), and each `exp` and each division stands alone.
#define LAYER_TG_MAX 1024

// The scores of thread `lid`'s positions; KEY(j) is key j of position t as a double.
#define LAYER_SCORES(KEY) \
    for (int t = int(lid); t < n; t += tgw) { \
        sf_u64 part[16]; \
        for (int l = 0; l < 16; l++) part[l] = 0ul; \
        for (int j = 0; j < body; j++) part[j % 16] = sf_add(part[j % 16], sf_mul(qh[j], KEY(j))); \
        sf_u64 acc = body > 0 ? ops_halve16(part) : 0ul; \
        for (int j = body; j < hd; j++) acc = sf_add(acc, sf_mul(qh[j], KEY(j))); \
        s[t] = sf_mul(acc, scale); \
    }

// s[t] becomes exp(s[t] - max) / sum, the sum added in order by thread 0.
#define LAYER_SOFTMAX \
    { \
        sf_u64 m = SF_NEG1E300; \
        for (int t = int(lid); t < n; t += tgw) if (sf_gt(s[t], m)) m = s[t]; \
        mxs[lid] = m; \
    } \
    threadgroup_barrier(mem_flags::mem_threadgroup); \
    if (lid == 0) { \
        sf_u64 m = mxs[0]; \
        for (int l = 1; l < tgw; l++) if (sf_gt(mxs[l], m)) m = mxs[l]; \
        shared[0] = m; \
    } \
    threadgroup_barrier(mem_flags::mem_threadgroup); \
    { \
        sf_u64 m = shared[0]; \
        for (int t = int(lid); t < n; t += tgw) s[t] = sf_exp(sf_sub(s[t], m)); \
    } \
    threadgroup_barrier(mem_flags::mem_device); \
    if (lid == 0) { \
        sf_u64 sum = 0ul; \
        for (int t = 0; t < n; t++) sum = sf_add(sum, s[t]); \
        shared[1] = sum; \
    } \
    threadgroup_barrier(mem_flags::mem_threadgroup); \
    { \
        sf_u64 sum = shared[1]; \
        for (int t = int(lid); t < n; t += tgw) s[t] = sf_div(s[t], sum); \
    } \
    threadgroup_barrier(mem_flags::mem_device);

// ---- Attention over a binary64 cache (ail-llm's default cache). `sc` is scratch of `maxn` doubles a head.
//   score[t] = q[h*hd ..].dot(kc[(t*nkv + kvh)*hd ..]) * scale        (type.coll.36's order)
//   e[t] = exp(score[t] - max); sum = e[0] + e[1] + ... in order
//   out[h*hd + f] = 0.0 + (e[0] / sum) * v[0][f] + (e[1] / sum) * v[1][f] + ... in order
kernel void attn_f64(
    device const sf_u64 *q [[buffer(0)]],
    device const sf_u64 *kc [[buffer(1)]],
    device const sf_u64 *vc [[buffer(2)]],
    device sf_u64 *sc [[buffer(3)]],
    device sf_u64 *out [[buffer(4)]],
    constant int &n [[buffer(5)]],
    constant int &nkv [[buffer(6)]],
    constant int &rep [[buffer(7)]],
    constant int &hd [[buffer(8)]],
    constant int &maxn [[buffer(9)]],
    constant int &scale_lo [[buffer(10)]],
    constant int &scale_hi [[buffer(11)]],
    constant int &tgw [[buffer(12)]],
    OPS_ARGS)
{
    threadgroup sf_u64 shared[2];
    threadgroup sf_u64 mxs[LAYER_TG_MAX];
    int h = int(gid);
    int kvh = h / rep;
    sf_u64 scale = ops_f64(uint(scale_lo), uint(scale_hi));
    device sf_u64 *s = sc + h * maxn;
    device const sf_u64 *qh = q + h * hd;
    int body = (hd / 16) * 16;
#define LAYER_KEY64(j) kc[(t * nkv + kvh) * hd + (j)]
    LAYER_SCORES(LAYER_KEY64)
    LAYER_SOFTMAX
    for (int f = int(lid); f < hd; f += tgw) {
        sf_u64 o = 0ul;
        for (int t = 0; t < n; t++) o = sf_add(o, sf_mul(s[t], vc[(t * nkv + kvh) * hd + f]));
        out[h * hd + f] = o;
    }
}

// ---- Attention over a half-precision cache: the numbers of `attn_f16` (ops.h, std.gpu.12), wide. `sc` is scratch of
// `maxn` doubles a head and `bs` of `hd * ((maxn + 15) / 16)` doubles a head: the dot of every (feature, block of 16
// positions) is taken on its own, and a feature's blocks are then added in order.
kernel void attn_wide_f16(
    device const sf_u64 *q [[buffer(0)]],
    device const ushort *kc [[buffer(1)]],
    device const ushort *vc [[buffer(2)]],
    device sf_u64 *sc [[buffer(3)]],
    device sf_u64 *bs [[buffer(4)]],
    device sf_u64 *out [[buffer(5)]],
    constant int &n [[buffer(6)]],
    constant int &nkv [[buffer(7)]],
    constant int &rep [[buffer(8)]],
    constant int &hd [[buffer(9)]],
    constant int &maxn [[buffer(10)]],
    constant int &scale_lo [[buffer(11)]],
    constant int &scale_hi [[buffer(12)]],
    constant int &tgw [[buffer(13)]],
    OPS_ARGS)
{
    threadgroup sf_u64 shared[2];
    threadgroup sf_u64 mxs[LAYER_TG_MAX];
    int h = int(gid);
    int kvh = h / rep;
    sf_u64 scale = ops_f64(uint(scale_lo), uint(scale_hi));
    device sf_u64 *s = sc + h * maxn;
    device const sf_u64 *qh = q + h * hd;
    int body = (hd / 16) * 16;
#define LAYER_KEY16(j) sf_from_f16(kc[(t * nkv + kvh) * hd + (j)])
    LAYER_SCORES(LAYER_KEY16)
    LAYER_SOFTMAX
    int nb = (n + 15) / 16;
    device sf_u64 *b = bs + h * hd * ((maxn + 15) / 16);
    for (int at = int(lid); at < hd * nb; at += tgw) {
        int f = at / nb;
        int j = at % nb;
        sf_u64 part[16];
        for (int l = 0; l < 16; l++) {
            int t = j * 16 + l;
            sf_u64 wv = t < n ? s[t] : 0ul;
            part[l] = sf_add(0ul, sf_mul(wv, t < n ? sf_from_f16(vc[(t * nkv + kvh) * hd + f]) : 0ul));
        }
        b[at] = ops_halve16(part);
    }
    threadgroup_barrier(mem_flags::mem_device);
    for (int f = int(lid); f < hd; f += tgw) {
        sf_u64 o = 0ul;
        for (int j = 0; j < nb; j++) o = sf_add(o, b[f * nb + j]);
        out[h * hd + f] = o;
    }
}
