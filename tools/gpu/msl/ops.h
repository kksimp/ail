// Device ops for a whole decode token with the CPU's bits (std.gpu.10-13, ADR 1351). A decode step's numbers are
// `float` (binary64) on the CPU, so every number here is a binary64 bit pattern in a `ulong`, and every operation
// is sf64.h's, in the order the CPU's expression has. Activations stay in device buffers between ops (one command
// buffer, see Device.run_all). Every kernel takes the same three trailing positions, so the C++ harness
// (tools/gpu/test_msl.sh) can run it: `i` the thread in the grid, `lid` in its threadgroup, `gid` the group.
//
// Constants that are numbers arrive as two 32-bit halves (`lo`, `hi`): Device.run_all binds 32-bit integers.
#ifdef __METAL_VERSION__
#define OPS_ARGS uint i [[thread_position_in_grid]], uint lid [[thread_position_in_threadgroup]], uint gid [[threadgroup_position_in_grid]]
#else
#define OPS_ARGS uint i, uint lid, uint gid
#endif

static inline sf_u64 ops_f64(uint lo, uint hi) { return (sf_u64(hi) << 32) | sf_u64(lo); }

// The dot of the std.tensor.5 order (type.coll.36): product `i` goes to partial sum `i % 16` for the first
// 16 * (n / 16), the partial sums halve, the products after them are added to the result in order.
// `p` holds the 16 partial sums, `acc` is the running total of a thread that owns the whole call.
static inline sf_u64 ops_halve16(SF_THREAD sf_u64 *s) {
    for (int l = 0; l < 8; l++) s[l] = sf_add(s[l], s[l + 8]);
    for (int l = 0; l < 4; l++) s[l] = sf_add(s[l], s[l + 4]);
    return sf_add(sf_add(s[0], s[2]), sf_add(s[1], s[3]));
}

// ---- RMSNorm: y[i] = x[i] * k * w[i], k = 1 / sqrt(ss / n + eps). One threadgroup of 64 threads.
// mode 0: ss = x[0]*x[0] + x[1]*x[1] + ... in order (ail-llm's `rms` today); mode 1: ss = x.dot(x) (std.tensor.5's order,
// 16 partial sums, run by 16 threads).
kernel void rms_f64(
    device const sf_u64 *x [[buffer(0)]],
    device const sf_u64 *w [[buffer(1)]],
    device sf_u64 *y [[buffer(2)]],
    constant int &n [[buffer(3)]],
    constant int &eps_lo [[buffer(4)]],
    constant int &eps_hi [[buffer(5)]],
    constant int &mode [[buffer(6)]],
    OPS_ARGS)
{
    threadgroup sf_u64 part[16];
    threadgroup sf_u64 kk[1];
    int body = (n / 16) * 16;
    // The products x[j] * x[j] are independent: all threads make them (in `y`, which the last loop overwrites), and
    // only the additions, whose order is the CPU's, are serial.
    for (int j = int(lid); j < n; j += 64) y[j] = sf_mul(x[j], x[j]);
    threadgroup_barrier(mem_flags::mem_device);
    if (mode == 1) {
        if (lid < 16) {
            sf_u64 acc = 0ul;
            for (int j = int(lid); j < body; j += 16) acc = sf_add(acc, y[j]);
            part[lid] = acc;
        }
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (lid == 0) {
        sf_u64 ss;
        if (mode == 1) {
            sf_u64 loc[16];
            for (int l = 0; l < 16; l++) loc[l] = part[l];
            ss = ops_halve16(loc);
            for (int j = body; j < n; j++) ss = sf_add(ss, y[j]);
        } else {
            ss = 0ul;
            for (int j = 0; j < n; j++) ss = sf_add(ss, y[j]);
        }
        sf_u64 nf = sf_from_i64(sf_i64(n));
        sf_u64 m = sf_add(sf_div(ss, nf), ops_f64(uint(eps_lo), uint(eps_hi)));
        kk[0] = sf_div(SF_ONE, sf_sqrt(m));
    }
    threadgroup_barrier(mem_flags::mem_device);
    sf_u64 k = kk[0];
    for (int j = int(lid); j < n; j += 64) y[j] = sf_mul(sf_mul(x[j], k), w[j]);
}

// ---- RoPE on `nh` heads of `hd` numbers, in place: v[b+i] = a*cs[i] - c*sn[i], v[b+i+half] = c*cs[i] + a*sn[i].
// One thread for each (head, i < hd / 2).
kernel void rope_f64(
    device sf_u64 *v [[buffer(0)]],
    device const sf_u64 *cs [[buffer(1)]],
    device const sf_u64 *sn [[buffer(2)]],
    constant int &hd [[buffer(3)]],
    OPS_ARGS)
{
    int half_ = hd / 2;
    int h = int(i) / half_;
    int k = int(i) % half_;
    int b = h * hd;
    sf_u64 a = v[b + k];
    sf_u64 c = v[b + k + half_];
    v[b + k] = sf_sub(sf_mul(a, cs[k]), sf_mul(c, sn[k]));
    v[b + k + half_] = sf_add(sf_mul(c, cs[k]), sf_mul(a, sn[k]));
}

// ---- out[i] = a[i] + b[i] (the residual).
kernel void add_f64(
    device const sf_u64 *a [[buffer(0)]],
    device const sf_u64 *b [[buffer(1)]],
    device sf_u64 *out [[buffer(2)]],
    OPS_ARGS)
{
    out[i] = sf_add(a[i], b[i]);
}

// ---- SwiGLU: out[i] = g[i] / (1.0 + exp(-g[i])) * u[i].
kernel void swiglu_f64(
    device const sf_u64 *g [[buffer(0)]],
    device const sf_u64 *u [[buffer(1)]],
    device sf_u64 *out [[buffer(2)]],
    OPS_ARGS)
{
    sf_u64 gi = g[i];
    sf_u64 e = sf_exp(sf_neg(gi));
    out[i] = sf_mul(sf_div(gi, sf_add(SF_ONE, e)), u[i]);
}

// ---- Appends a position to the half-precision KV cache: kc and vc hold `w` halves a position, position-major.
// The rounding is to nearest even, once from the double (type.bytes.21).
kernel void kv_append_f16(
    device const sf_u64 *k [[buffer(0)]],
    device const sf_u64 *v [[buffer(1)]],
    device ushort *kc [[buffer(2)]],
    device ushort *vc [[buffer(3)]],
    constant int &pos [[buffer(4)]],
    constant int &w [[buffer(5)]],
    OPS_ARGS)
{
    kc[pos * w + int(i)] = ushort(sf_to_f16(k[i]));
    vc[pos * w + int(i)] = ushort(sf_to_f16(v[i]));
}

// ---- Attention of every query head over positions 0..n-1 of a half-precision cache (ail-llm's `head_out`, f16 path).
// One threadgroup of 64 threads a head; `sc` is scratch of `maxn` doubles a head.
//   score[t] = q[h*hd ..].dot_f16(kc[(t*nkv + kvh)*hd ..]) * scale
//   e[t] = exp(score[t] - max); sum = e[0] + e[1] + ... in order; wt[t] = e[t] / sum
//   out[h*hd + i] += wt[t0..t0+16].dot_f16(vc[t0..t0+16][kvh*hd + i]) for the blocks of 16 positions in order.
kernel void attn_f16(
    device const sf_u64 *q [[buffer(0)]],
    device const ushort *kc [[buffer(1)]],
    device const ushort *vc [[buffer(2)]],
    device sf_u64 *sc [[buffer(3)]],
    device sf_u64 *out [[buffer(4)]],
    constant int &n [[buffer(5)]],
    constant int &nkv [[buffer(6)]],
    constant int &rep [[buffer(7)]],
    constant int &hd [[buffer(8)]],
    constant int &maxn [[buffer(9)]],
    constant int &scale_lo [[buffer(10)]],
    constant int &scale_hi [[buffer(11)]],
    OPS_ARGS)
{
    threadgroup sf_u64 sumbuf[2];
    int h = int(gid);
    int kvh = h / rep;
    sf_u64 scale = ops_f64(uint(scale_lo), uint(scale_hi));
    device sf_u64 *s = sc + h * maxn;
    device const sf_u64 *qh = q + h * hd;
    int body = (hd / 16) * 16;
    for (int t = int(lid); t < n; t += 64) {
        device const ushort *kp = kc + (t * nkv + kvh) * hd;
        sf_u64 part[16];
        for (int l = 0; l < 16; l++) part[l] = 0ul;
        for (int j = 0; j < body; j++) part[j % 16] = sf_add(part[j % 16], sf_mul(qh[j], sf_from_f16(kp[j])));
        sf_u64 acc = body > 0 ? ops_halve16(part) : 0ul;
        for (int j = body; j < hd; j++) acc = sf_add(acc, sf_mul(qh[j], sf_from_f16(kp[j])));
        s[t] = sf_mul(acc, scale);
    }
    threadgroup_barrier(mem_flags::mem_device);
    if (lid == 0) {
        sf_u64 mx = SF_NEG1E300;  // -1.0e300, the CPU's starting maximum
        for (int t = 0; t < n; t++) if (sf_gt(s[t], mx)) mx = s[t];
        sf_u64 sum = 0ul;
        for (int t = 0; t < n; t++) {
            sf_u64 e = sf_exp(sf_sub(s[t], mx));
            s[t] = e;
            sum = sf_add(sum, e);
        }
        sumbuf[0] = sum;
    }
    threadgroup_barrier(mem_flags::mem_device);
    sf_u64 sum = sumbuf[0];
    for (int t = int(lid); t < n; t += 64) s[t] = sf_div(s[t], sum);
    threadgroup_barrier(mem_flags::mem_device);
    int nb = (n + 15) / 16;
    for (int f = int(lid); f < hd; f += 64) {
        sf_u64 o = 0ul;
        for (int j = 0; j < nb; j++) {
            sf_u64 part[16];
            for (int l = 0; l < 16; l++) {
                int t = j * 16 + l;
                sf_u64 wv = t < n ? s[t] : 0ul;
                part[l] = sf_add(0ul, sf_mul(wv, t < n ? sf_from_f16(vc[(t * nkv + kvh) * hd + f]) : 0ul));
            }
            o = sf_add(o, ops_halve16(part));
        }
        out[h * hd + f] = o;
    }
}

// ---- The index of the first largest number of x[0..n) (ail-llm's `argmax`): out[0]. One threadgroup of 256 threads.
kernel void argmax_f64(
    device const sf_u64 *x [[buffer(0)]],
    device int *out [[buffer(1)]],
    constant int &n [[buffer(2)]],
    OPS_ARGS)
{
    threadgroup sf_u64 bv[256];
    threadgroup int bi[256];
    int best = int(lid) < n ? int(lid) : 0;
    for (int j = int(lid) + 256; j < n; j += 256) if (sf_gt(x[j], x[best])) best = j;
    bv[lid] = x[best];
    bi[lid] = best;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (lid == 0) {
        int b = bi[0];
        sf_u64 v = bv[0];
        for (int l = 1; l < 256; l++) {
            if (sf_gt(bv[l], v) || (!sf_gt(v, bv[l]) && bi[l] < b)) { v = bv[l]; b = bi[l]; }
        }
        out[0] = b;
    }
}

// ---- The finished double of a row from the integer sums of a kernel (std.gpu.11): one thread for each (row, lane),
// adding the groups of the row IN ORDER with the CPU's expression for the format, each product and sum rounded.
// `sums` holds `plane * pstride + (row * groups + g) * tw + lane` as a 32-bit integer, the order of `block_u4i8`'s output
// (and of the integer kernels of the other formats). The scale and bias of (row, g) are halves at `sc[soff + row * srow
// + g * sgrp]` and `bi[boff + row * brow + g * bgrp]` (for Q4_0 / Q8_0 `sc` may be the weight buffer itself: the half at
// the start of the block); the activation side of (lane, g) is `sx[lane * groups + g]`, `cx[...]`, `xs[...]`, doubles.
// v = s0 + 256 * s1 + 65536 * s2 for 3 planes, s0 for 1. With g the groups of the row:
//   mode 0 (MLX 4-bit, 3 planes): acc += s[g] * sx[g] * float(v) + b[g] * xs[g]
//   mode 1 (MLX 4-bit, 1 plane):  acc += s[g] * (sx[g] * float(v) + cx[g]) + b[g] * xs[g]
//   mode 2 (Q4_0, Q8_0, 3 planes): acc += d[g] * sx[g] * float(v)       (d is `sc`)
//   mode 3 (Q4_0, Q8_0, 1 plane):  acc += d[g] * (sx[g] * float(v) + cx[g])
//   mode 4 (Q4_K): acc += sx[g] * (d[g] * float(A) - dmin[g] * float(B))  (d is `sc`, dmin `bi`, A plane 0, B plane 1)
//   mode 5 (Q4_K, Q5_K, Q2_K, 3 planes): mode 4 with A = a0 + 256 * a1 + 65536 * a2, plane p of A at `at + p` (the
//     planes in lanes 0 to 2 of the exact mode's `tw` 4; `lanes` 1) and B alike from `pstride + at` (kksimp/ail#2473)
//   modes 6, 7 (Q6_K, 3 planes and 1 plane), 8, 9 (Q3_K, 3 and 1): 16 sums a super-block, `groups` 16 * nb; `sc` is the
//     weights' bytes, super-block g / 16 of the row at byte soff + row * srow + (g / 16) * sgrp. For each pair (g, g + 1),
//     dd the block's half `d` (byte 208 of Q6_K, 108 of Q3_K), sa = dd * scale[g], sb = dd * scale[g + 1] (Q6_K the i8 at
//     byte 192 + j, Q3_K the 6-bit scale of ggml minus 32): 3 planes (in lanes as in mode 5) one statement
//     acc += sa * sx[g] * float(va) + sb * sx[g + 1] * float(vb); 1 plane acc += sa * (sx[g] * float(s[g]) + cx[g]) and
//     then acc += sb * (sx[g + 1] * float(s[g + 1]) + cx[g + 1]) (ail-llm `rows16`)
// `lanes` lanes are folded (thread i is row i / lanes, lane i % lanes; `tw` is only the sums' stride per group, so a
// one-token fold of a `tw` 4 kernel has lanes 1) and out[i] is the double, starting from 0.0. `sfmt` 0 reads the scales and
// biases as IEEE halves, 1 as bfloat16.
static inline sf_u64 sfld(ushort h, int sfmt) { return sfmt == 1 ? sf_from_bf16(sf_u32(h)) : sf_from_f16(sf_u32(h)); }
// The scale of group j (0 to 15) of the Q6_K (`q3` false) or Q3_K block at `b` (modes 6 to 9 of `fold_f64`).
static inline int kscale16(device const uchar *b, int j, bool q3) {
    if (!q3) return int(char(b[192 + j]));
    int lo = j < 8 ? int(b[96 + j]) & 15 : int(b[96 + j - 8]) >> 4;
    int hi = (int(b[104 + j % 4]) >> (2 * (j / 4))) & 3;
    return (lo | (hi << 4)) - 32;
}
// The integer of three planes in lanes at `p`, `p + 1`, `p + 2`: a0 + 256 * a1 + 65536 * a2.
static inline sf_u64 kplanes3(device const int *p) { return sf_from_i64(sf_i64(p[0]) + 256 * sf_i64(p[1]) + 65536 * sf_i64(p[2])); }

kernel void fold_f64(
    device const int *sums [[buffer(0)]],
    device const ushort *sc [[buffer(1)]],
    device const ushort *bi [[buffer(2)]],
    device const sf_u64 *sx [[buffer(3)]],
    device const sf_u64 *cx [[buffer(4)]],
    device const sf_u64 *xs [[buffer(5)]],
    device sf_u64 *out [[buffer(6)]],
    constant int &groups [[buffer(7)]],
    constant int &tw [[buffer(8)]],
    constant int &mode [[buffer(9)]],
    constant int &pstride [[buffer(10)]],
    constant int &soff [[buffer(11)]],
    constant int &srow [[buffer(12)]],
    constant int &sgrp [[buffer(13)]],
    constant int &boff [[buffer(14)]],
    constant int &brow [[buffer(15)]],
    constant int &bgrp [[buffer(16)]],
    constant int &lanes [[buffer(17)]],
    constant int &sfmt [[buffer(18)]],
    OPS_ARGS)
{
    int lane = int(i) % lanes;
    int row = int(i) / lanes;
    sf_u64 acc = 0ul;
    if (mode >= 6) {
        device const uchar *wb = (device const uchar *)sc;
        bool q3 = mode >= 8;
        bool three = mode == 6 || mode == 8;
        int dat = q3 ? 108 : 208;
        for (int g = 0; g + 1 < groups; g += 2) {
            device const uchar *blk = wb + soff + row * srow + (g / 16) * sgrp;
            sf_u64 dd = sf_from_f16(sf_u32(ushort(blk[dat]) | ushort(ushort(blk[dat + 1]) << 8)));
            sf_u64 sa = sf_mul(dd, sf_from_i64(sf_i64(kscale16(blk, g % 16, q3))));
            sf_u64 sb = sf_mul(dd, sf_from_i64(sf_i64(kscale16(blk, g % 16 + 1, q3))));
            int at = (row * groups + g) * tw + lane;
            sf_u64 sx0 = sx[lane * groups + g];
            sf_u64 sx1 = sx[lane * groups + g + 1];
            if (three) {
                acc = sf_add(acc, sf_add(sf_mul(sf_mul(sa, sx0), kplanes3(sums + at)), sf_mul(sf_mul(sb, sx1), kplanes3(sums + at + tw))));
            } else {
                acc = sf_add(acc, sf_mul(sa, sf_add(sf_mul(sx0, sf_from_i64(sf_i64(sums[at]))), cx[lane * groups + g])));
                acc = sf_add(acc, sf_mul(sb, sf_add(sf_mul(sx1, sf_from_i64(sf_i64(sums[at + tw]))), cx[lane * groups + g + 1])));
            }
        }
        out[i] = acc;
        return;
    }
    for (int g = 0; g < groups; g++) {
        int at = (row * groups + g) * tw + lane;
        sf_u64 sxg = sx[lane * groups + g];
        sf_u64 s = sfld(sc[soff + row * srow + g * sgrp], sfmt);
        sf_u64 term;
        if (mode == 4 || mode == 5) {
            sf_u64 dmin = sfld(bi[boff + row * brow + g * bgrp], sfmt);
            sf_u64 fa = mode == 5 ? kplanes3(sums + at) : sf_from_i64(sf_i64(sums[at]));
            sf_u64 fb = mode == 5 ? kplanes3(sums + pstride + at) : sf_from_i64(sf_i64(sums[pstride + at]));
            term = sf_mul(sxg, sf_sub(sf_mul(s, fa), sf_mul(dmin, fb)));
        } else {
            sf_i64 v = sf_i64(sums[at]);
            if (mode == 0 || mode == 2) v += 256 * sf_i64(sums[pstride + at]) + 65536 * sf_i64(sums[2 * pstride + at]);
            sf_u64 fv = sf_from_i64(v);
            if (mode == 0) {
                sf_u64 b = sfld(bi[boff + row * brow + g * bgrp], sfmt);
                term = sf_add(sf_mul(sf_mul(s, sxg), fv), sf_mul(b, xs[lane * groups + g]));
            } else if (mode == 1) {
                sf_u64 b = sfld(bi[boff + row * brow + g * bgrp], sfmt);
                term = sf_add(sf_mul(s, sf_add(sf_mul(sxg, fv), cx[lane * groups + g])), sf_mul(b, xs[lane * groups + g]));
            } else if (mode == 2) {
                term = sf_mul(sf_mul(s, sxg), fv);
            } else {
                term = sf_mul(s, sf_add(sf_mul(sxg, fv), cx[lane * groups + g]));
            }
        }
        acc = sf_add(acc, term);
    }
    out[i] = acc;
}

// ---- Attention in four passes with many more threads (the same numbers as `attn_f16`, which stays as the one-kernel
// reference): scores, softmax, block dots, block sums. `sc` holds, a head after a head, `maxn` weights and then
// `hd * nb` block dots (nb = (maxn + 15) / 16), so its size is heads * (maxn + hd * nb) doubles.

// Pass 1: score[h][t]. A threadgroup of 64 threads is 4 positions of 16 lanes; lane l adds the products j = l, l + 16, ...
// below 16 * (hd / 16) in order, and the first lane of a position halves, adds the tail and multiplies by the scale.
// Dispatch heads * ((n + 3) / 4) threadgroups of 64.
kernel void attn_scores_f16(
    device const sf_u64 *q [[buffer(0)]],
    device const ushort *kc [[buffer(1)]],
    device sf_u64 *sc [[buffer(2)]],
    constant int &n [[buffer(3)]],
    constant int &nkv [[buffer(4)]],
    constant int &rep [[buffer(5)]],
    constant int &hd [[buffer(6)]],
    constant int &maxn [[buffer(7)]],
    constant int &scale_lo [[buffer(8)]],
    constant int &scale_hi [[buffer(9)]],
    OPS_ARGS)
{
    threadgroup sf_u64 tp[64];
    int blocks = (n + 3) / 4;
    int h = int(gid) / blocks;
    int t = (int(gid) % blocks) * 4 + int(lid) / 16;
    int l = int(lid) % 16;
    int kvh = h / rep;
    int body = (hd / 16) * 16;
    sf_u64 acc = 0ul;
    if (t < n) {
        device const ushort *kp = kc + (t * nkv + kvh) * hd;
        device const sf_u64 *qh = q + h * hd;
        for (int j = l; j < body; j += 16) acc = sf_add(acc, sf_mul(qh[j], sf_from_f16(kp[j])));
    }
    tp[lid] = acc;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (l == 0 && t < n) {
        sf_u64 p[16];
        for (int k = 0; k < 16; k++) p[k] = tp[lid + k];
        sf_u64 r = body > 0 ? ops_halve16(p) : 0ul;
        device const ushort *kp = kc + (t * nkv + kvh) * hd;
        device const sf_u64 *qh = q + h * hd;
        for (int j = body; j < hd; j++) r = sf_add(r, sf_mul(qh[j], sf_from_f16(kp[j])));
        sc[h * (maxn + hd * ((maxn + 15) / 16)) + t] = sf_mul(r, ops_f64(uint(scale_lo), uint(scale_hi)));
    }
}

// Pass 2: weights in place. One threadgroup of 64 a head: the maximum (any order), exp(score - max) in parallel, the sum
// added in order by one thread, the division in parallel. Dispatch heads threadgroups of 64.
kernel void attn_softmax_f16(
    device sf_u64 *sc [[buffer(0)]],
    constant int &n [[buffer(1)]],
    constant int &hd [[buffer(2)]],
    constant int &maxn [[buffer(3)]],
    OPS_ARGS)
{
    threadgroup sf_u64 red[64];
    threadgroup sf_u64 sumbuf[1];
    device sf_u64 *s = sc + int(gid) * (maxn + hd * ((maxn + 15) / 16));
    sf_u64 mx = SF_NEG1E300;
    for (int t = int(lid); t < n; t += 64) if (sf_gt(s[t], mx)) mx = s[t];
    red[lid] = mx;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (lid == 0) {
        for (int l = 1; l < 64; l++) if (sf_gt(red[l], mx)) mx = red[l];
        red[0] = mx;
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    mx = red[0];
    for (int t = int(lid); t < n; t += 64) s[t] = sf_exp(sf_sub(s[t], mx));
    threadgroup_barrier(mem_flags::mem_device);
    if (lid == 0) {
        sf_u64 sum = 0ul;
        for (int t = 0; t < n; t++) sum = sf_add(sum, s[t]);
        sumbuf[0] = sum;
    }
    threadgroup_barrier(mem_flags::mem_device);
    sf_u64 sum = sumbuf[0];
    for (int t = int(lid); t < n; t += 64) s[t] = sf_div(s[t], sum);
}

// Pass 3: the dot of one block of 16 positions, for (head, feature, block): 16 products, halved. Dispatch
// heads * hd * nb threads, nb = (n + 15) / 16.
kernel void attn_blocks_f16(
    device const ushort *vc [[buffer(0)]],
    device sf_u64 *sc [[buffer(1)]],
    constant int &n [[buffer(2)]],
    constant int &nkv [[buffer(3)]],
    constant int &rep [[buffer(4)]],
    constant int &hd [[buffer(5)]],
    constant int &maxn [[buffer(6)]],
    OPS_ARGS)
{
    int nb = (n + 15) / 16;
    int j = int(i) % nb;
    int f = (int(i) / nb) % hd;
    int h = int(i) / (nb * hd);
    int kvh = h / rep;
    device sf_u64 *s = sc + h * (maxn + hd * ((maxn + 15) / 16));
    sf_u64 part[16];
    for (int l = 0; l < 16; l++) {
        int t = j * 16 + l;
        sf_u64 wv = t < n ? s[t] : 0ul;
        part[l] = sf_add(0ul, sf_mul(wv, t < n ? sf_from_f16(vc[(t * nkv + kvh) * hd + f]) : 0ul));
    }
    s[maxn + f * ((maxn + 15) / 16) + j] = ops_halve16(part);
}

// Pass 4: out[h * hd + f] = the block dots added in order. Dispatch heads * hd threads.
kernel void attn_sum_f16(
    device const sf_u64 *sc [[buffer(0)]],
    device sf_u64 *out [[buffer(1)]],
    constant int &n [[buffer(2)]],
    constant int &hd [[buffer(3)]],
    constant int &maxn [[buffer(4)]],
    OPS_ARGS)
{
    int f = int(i) % hd;
    int h = int(i) / hd;
    device const sf_u64 *s = sc + h * (maxn + hd * ((maxn + 15) / 16)) + maxn + f * ((maxn + 15) / 16);
    sf_u64 o = 0ul;
    int nb = (n + 15) / 16;
    for (int j = 0; j < nb; j++) o = sf_add(o, s[j]);
    out[i] = o;
}
