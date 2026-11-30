// Token-batched kernels of the f32 profile for prefill (std.gpu.27 to std.gpu.36, ADR 1370). Compiled after ops32.h and
// layer32.h, as MSL and as C++ (tools/gpu/layer/replay.cpp). Each kernel is the kernel of the one-token decode step with a
// token dimension added to its grid and its offsets, and not one operation changed: token `t` of a batch gets exactly the
// bits the decode step gives that token at position `pos0 + t`, so a cache filled by a batch equals the cache filled by
// decoding the same tokens one at a time. Vectors of a batch are token-major (`x[t * n + j]`).
//
// A product of `ntok` tokens runs the integer kernel `u4i8` (std.gpu.9) with `tw = planes * ntok` lanes (`planes` 3, or 1 for
// the 8-bit activations of `layer32_pack_group`), plane-major: lane `plane * ntok + t` holds digit plane `plane` of token `t`. Its sums are `sums[(row * groups + g) * tw + lane]`.

// ---- std.gpu.27: RMSNorm of tokens `base ..` of `x` (one threadgroup of 64 each): `rms_f32` with the vector at
// `(base + gid) * n`.
kernel void rms_tok_f32(
    device const float *x [[buffer(0)]],
    device const float *w [[buffer(1)]],
    device float *y [[buffer(2)]],
    constant int &n [[buffer(3)]],
    constant int &eps_bits [[buffer(4)]],
    constant int &mode [[buffer(5)]],
    constant int &base [[buffer(6)]],
    OPS_ARGS)
{
    threadgroup float part[16];
    threadgroup float kk[1];
    int off = (base + int(gid)) * n;
    int body = (n / 16) * 16;
    for (int j = int(lid); j < n; j += 64) y[off + j] = x[off + j] * x[off + j];
    threadgroup_barrier(mem_flags::mem_device);
    if (mode == 1 && lid < 16) {
        float acc = 0.0f;
        for (int j = int(lid); j < body; j += 16) acc = acc + y[off + j];
        part[lid] = acc;
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (lid == 0) {
        float ss;
        if (mode == 1) {
            float loc[16];
            for (int l = 0; l < 16; l++) loc[l] = part[l];
            ss = e32_halve16(loc);
            for (int j = body; j < n; j++) ss = ss + y[off + j];
        } else {
            ss = 0.0f;
            for (int j = 0; j < n; j++) ss = ss + y[off + j];
        }
        float m = ss / float(n) + as_type<float>(eps_bits);
        kk[0] = 1.0f / f32_sqrt(m);
    }
    threadgroup_barrier(mem_flags::mem_device);
    float k = kk[0];
    for (int j = int(lid); j < n; j += 64) y[off + j] = x[off + j] * k * w[j];
}

// ---- std.gpu.28: the packing of `ntok` tokens (rows `tok0 ..` of `x`, `cols` numbers each) for a product of `tw = planes * ntok`
// lanes: `pack_planes_f32` (or, with `planes` 1, `layer32_pack_group`'s one digit and its scale from the largest magnitude) for each (token, group), with the digits of token `t` written to lanes `p * ntok + t`, and
// `sx` and `xs` token-major (`sx[t * groups + g]`). One thread a (token, group).
kernel void pack_tok_f32(
    device const float *x [[buffer(0)]],
    device uchar *xt [[buffer(1)]],
    device float *sx [[buffer(2)]],
    device float *xs [[buffer(3)]],
    constant int &group [[buffer(4)]],
    constant int &lim [[buffer(5)]],
    constant int &cols [[buffer(6)]],
    constant int &ntok [[buffer(7)]],
    constant int &tok0 [[buffer(8)]],
    constant int &planes [[buffer(9)]],
    OPS_ARGS)
{
    int groups = cols / group;
    int t = int(i) / groups;
    int g = int(i) % groups;
    int tw = planes * ntok;
    device const float *xr = x + (tok0 + t) * cols;
    int g0 = g * group;
    float sa = 0.0f;
    float mx = 0.0f;
    float sum = 0.0f;
    for (int j = g0; j < g0 + group; j++) {
        float v = xr[j];
        float a = v < 0.0f ? -v : v;
        sa = sa + a;
        if (a > mx) mx = a;
        sum = sum + v;
    }
    float s;
    if (planes == 1) s = mx > 0.0f ? mx / 127.0f : 1.0f;
    else s = sa > 0.0f ? sa / float(lim) : 1.0f;
    float inv = 1.0f / s;
    sx[t * groups + g] = s;
    xs[t * groups + g] = sum;
    int half_ = group / 2;
    for (int j = 0; j < group; j++) {
        float v = xr[g0 + j] * inv;
        int xi = int(v);
        float d = v - float(xi);
        if (d >= 0.5f) xi = xi + 1;
        else if (d <= -0.5f) xi = xi - 1;
        int c = g0 + (j % 2) * half_ + j / 2;
        int at = ((c / 4) * tw + t) * 4 + c % 4;
        if (planes == 1) {
            xt[at] = uchar(xi & 255);
        } else {
            int d0 = ((xi + 128) & 255) - 128;
            int r1 = (xi - d0) >> 8;
            int d1 = ((r1 + 128) & 255) - 128;
            int d2 = (r1 - d1) >> 8;
            xt[at] = uchar(d0 & 255);
            xt[at + 4 * ntok] = uchar(d1 & 255);
            xt[at + 8 * ntok] = uchar(d2 & 255);
        }
    }
}

// ---- std.gpu.29: the finished floats of a product of `ntok` tokens from the sums of `u4i8` with `planes * ntok` lanes: `fold_f32`
// in mode 0 (`planes` 3 or 1, `pstride` `ntok`), the bias (when `hasb`) added after the sum as `add_f32` adds it, and the
// output token-major (`out[t * rows + row]`). Threadgroups of 32, one per (row, token).
kernel void fold_tok_f32(
    device const int *sums [[buffer(0)]],
    device const ushort *sc [[buffer(1)]],
    device const ushort *bi [[buffer(2)]],
    device const float *sx [[buffer(3)]],
    device const float *xs [[buffer(4)]],
    device const float *bias [[buffer(5)]],
    device float *out [[buffer(6)]],
    constant int &groups [[buffer(7)]],
    constant int &ntok [[buffer(8)]],
    constant int &rows [[buffer(9)]],
    constant int &hasb [[buffer(10)]],
    constant int &sfmt [[buffer(11)]],
    constant int &planes [[buffer(12)]],
    OPS_ARGS)
{
    threadgroup float terms[32];
    int idx = int(gid);
    int lane = idx % ntok;
    int row = idx / ntok;
    int tw = planes * ntok;
    float acc = 0.0f;
    for (int g0 = 0; g0 < groups; g0 += 32) {
        int g = g0 + int(lid);
        float term = 0.0f;
        if (g < groups) {
            int at = (row * groups + g) * tw + lane;
            float sxg = sx[lane * groups + g];
            float s = e32_scale(sc[row * groups + g], sfmt);
            float b = e32_scale(bi[row * groups + g], sfmt);
            long v = long(sums[at]);
            if (planes == 3) v += 256 * long(sums[ntok + at]) + 65536 * long(sums[2 * ntok + at]);
            float fv = float(v);
            term = s * sxg * fv + b * xs[lane * groups + g];
        }
        terms[lid] = term;
        threadgroup_barrier(mem_flags::mem_threadgroup);
        if (lid == 0) {
            int cnt = groups - g0 < 32 ? groups - g0 : 32;
            for (int k = 0; k < cnt; k++) acc = acc + terms[k];
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
    }
    if (lid == 0) out[lane * rows + row] = hasb != 0 ? acc + bias[row] : acc;
}

// ---- std.gpu.30: RoPE of the first `heads` heads of each token of a batch (the q and k heads of a stacked product, rows of
// `stride` numbers), token `t` with the cosines and sines `cs[t * (hd / 2) ..]`: `rope_f32` per token. One thread a
// (token, head, pair).
kernel void rope_tok_f32(
    device float *v [[buffer(0)]],
    device const float *cs [[buffer(1)]],
    device const float *sn [[buffer(2)]],
    constant int &hd [[buffer(3)]],
    constant int &stride [[buffer(4)]],
    constant int &heads [[buffer(5)]],
    OPS_ARGS)
{
    int half_ = hd / 2;
    int per = heads * half_;
    int t = int(i) / per;
    int r = int(i) % per;
    int h = r / half_;
    int k = r % half_;
    int b = t * stride + h * hd;
    float a = v[b + k];
    float c = v[b + k + half_];
    v[b + k] = a * cs[t * half_ + k] - c * sn[t * half_ + k];
    v[b + k + half_] = c * cs[t * half_ + k] + a * sn[t * half_ + k];
}

// ---- std.gpu.31: the keys and values of a batch into the half-precision caches at positions `pos0 + t`: `kv_append_at_f32`
// per token, the key of token `t` at `qkv[t * stride + off ..]` and its value `w` numbers after. One thread a (token, number).
kernel void kv_append_tok_f32(
    device const float *qkv [[buffer(0)]],
    device ushort *kc [[buffer(1)]],
    device ushort *vc [[buffer(2)]],
    constant int &pos0 [[buffer(3)]],
    constant int &w [[buffer(4)]],
    constant int &off [[buffer(5)]],
    constant int &stride [[buffer(6)]],
    OPS_ARGS)
{
    int t = int(i) / w;
    int e = int(i) % w;
    kc[(pos0 + t) * w + e] = as_type<ushort>(half(qkv[t * stride + off + e]));
    vc[(pos0 + t) * w + e] = as_type<ushort>(half(qkv[t * stride + off + w + e]));
}

// ---- std.gpu.32 to std.gpu.35: causal attention of a batch, the four passes of ops32.h with token `t` attending positions
// `0 .. pos0 + t` (`n = pos0 + t + 1`). `maxn = pos0 + ntok`; the scratch of a (token, head) is
// `maxn + hd * nbm` floats (`nbm = (maxn + 15) / 16`), at index `token * nh + head`. A grid is sized for `maxn` and the
// threads past a token's `n` do nothing.

// std.gpu.32: scores, threadgroups of 64, one per (token, head, block of 4 positions).
kernel void attn_scores_tok_f32(
    device const float *q [[buffer(0)]],
    device const ushort *kc [[buffer(1)]],
    device float *sc [[buffer(2)]],
    constant int &pos0 [[buffer(3)]],
    constant int &nkv [[buffer(4)]],
    constant int &rep [[buffer(5)]],
    constant int &hd [[buffer(6)]],
    constant int &maxn [[buffer(7)]],
    constant int &scale_bits [[buffer(8)]],
    constant int &nh [[buffer(9)]],
    constant int &qstride [[buffer(10)]],
    OPS_ARGS)
{
    threadgroup float tp[64];
    int bm = (maxn + 3) / 4;
    int th = int(gid) / bm;
    int blk = int(gid) % bm;
    int tok = th / nh;
    int h = th % nh;
    int n = pos0 + tok + 1;
    int t = blk * 4 + int(lid) / 16;
    int l = int(lid) % 16;
    int kvh = h / rep;
    int body = (hd / 16) * 16;
    float acc = 0.0f;
    if (t < n) {
        device const ushort *kp = kc + (t * nkv + kvh) * hd;
        device const float *qh = q + tok * qstride + h * hd;
        for (int j = l; j < body; j += 16) acc = acc + qh[j] * e32_f16(kp[j]);
    }
    tp[lid] = acc;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (l == 0 && t < n) {
        float p[16];
        for (int k = 0; k < 16; k++) p[k] = tp[lid + k];
        float r = body > 0 ? e32_halve16(p) : 0.0f;
        device const ushort *kp = kc + (t * nkv + kvh) * hd;
        device const float *qh = q + tok * qstride + h * hd;
        for (int j = body; j < hd; j++) r = r + qh[j] * e32_f16(kp[j]);
        sc[th * (maxn + hd * ((maxn + 15) / 16)) + t] = r * as_type<float>(scale_bits);
    }
}

// std.gpu.33: softmax, threadgroups of 64, one per (token, head).
kernel void attn_softmax_tok_f32(
    device float *sc [[buffer(0)]],
    constant int &pos0 [[buffer(1)]],
    constant int &hd [[buffer(2)]],
    constant int &maxn [[buffer(3)]],
    constant int &nh [[buffer(4)]],
    OPS_ARGS)
{
    threadgroup float red[64];
    threadgroup float sumbuf[1];
    int n = pos0 + int(gid) / nh + 1;
    device float *s = sc + int(gid) * (maxn + hd * ((maxn + 15) / 16));
    float mx = -1.0e30f;
    for (int t = int(lid); t < n; t += 64) if (s[t] > mx) mx = s[t];
    red[lid] = mx;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (lid == 0) {
        for (int l = 1; l < 64; l++) if (red[l] > mx) mx = red[l];
        red[0] = mx;
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    mx = red[0];
    for (int t = int(lid); t < n; t += 64) s[t] = e32_exp(s[t] - mx);
    threadgroup_barrier(mem_flags::mem_device);
    if (lid == 0) {
        float sum = 0.0f;
        for (int t = 0; t < n; t++) sum = sum + s[t];
        sumbuf[0] = sum;
    }
    threadgroup_barrier(mem_flags::mem_device);
    float sum = sumbuf[0];
    for (int t = int(lid); t < n; t += 64) s[t] = s[t] / sum;
}

// std.gpu.34: the weighted values of each block of 16 positions, one thread a (token, head, feature, block of `nbm`).
kernel void attn_blocks_tok_f32(
    device const ushort *vc [[buffer(0)]],
    device float *sc [[buffer(1)]],
    constant int &pos0 [[buffer(2)]],
    constant int &nkv [[buffer(3)]],
    constant int &rep [[buffer(4)]],
    constant int &hd [[buffer(5)]],
    constant int &maxn [[buffer(6)]],
    constant int &nh [[buffer(7)]],
    OPS_ARGS)
{
    int nbm = (maxn + 15) / 16;
    int j = int(i) % nbm;
    int f = (int(i) / nbm) % hd;
    int th = int(i) / (nbm * hd);
    int h = th % nh;
    int n = pos0 + th / nh + 1;
    if (j >= (n + 15) / 16) return;
    int kvh = h / rep;
    device float *s = sc + th * (maxn + hd * nbm);
    float part[16];
    for (int l = 0; l < 16; l++) {
        int t = j * 16 + l;
        float wv = t < n ? s[t] : 0.0f;
        part[l] = 0.0f + wv * (t < n ? e32_f16(vc[(t * nkv + kvh) * hd + f]) : 0.0f);
    }
    s[maxn + f * nbm + j] = e32_halve16(part);
}

// std.gpu.35: the blocks added in order into the output, one thread a (token, head, feature); `out[token * nh * hd ..]`.
kernel void attn_sum_tok_f32(
    device const float *sc [[buffer(0)]],
    device float *out [[buffer(1)]],
    constant int &pos0 [[buffer(2)]],
    constant int &hd [[buffer(3)]],
    constant int &maxn [[buffer(4)]],
    constant int &nh [[buffer(5)]],
    OPS_ARGS)
{
    int nbm = (maxn + 15) / 16;
    int f = int(i) % hd;
    int th = int(i) / hd;
    int n = pos0 + th / nh + 1;
    device const float *s = sc + th * (maxn + hd * nbm) + maxn + f * nbm;
    float o = 0.0f;
    int nb = (n + 15) / 16;
    for (int j = 0; j < nb; j++) o = o + s[j];
    out[i] = o;
}

// ---- std.gpu.36: SwiGLU of a batch from the stacked gate and up product (`gu[t * 2n ..]` gate, `gu[t * 2n + n ..]` up):
// `swiglu_at_f32` per token. One thread a (token, number).
kernel void swiglu_tok_f32(
    device const float *gu [[buffer(0)]],
    device float *out [[buffer(1)]],
    constant int &n [[buffer(2)]],
    OPS_ARGS)
{
    int t = int(i) / n;
    int k = int(i) % n;
    float gi = gu[t * 2 * n + k];
    out[i] = gi / (1.0f + e32_exp(-gi)) * gu[t * 2 * n + n + k];
}
