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

// `attn_blocks4_f32` (layer32.h) and `attn_sum_h` in one kernel: thread i is output f = i % hd of head h = i / hd. For each
// block of 16 positions in order it makes that block's number as `attn_blocks4_f32` makes its lane of f (the same terms, the
// same tree), then adds it to the sum as `attn_sum_h` does: the bits of the two jobs, with no scratch round trip and one
// dispatch fewer.
#ifdef __METAL_VERSION__
kernel void attn_bsum_h(
    device const ushort *vc [[buffer(0)]],
    device const float *sc [[buffer(1)]],
    device half *out [[buffer(2)]],
    constant int &n [[buffer(3)]],
    constant int &nkv [[buffer(4)]],
    constant int &rep [[buffer(5)]],
    constant int &hd [[buffer(6)]],
    constant int &maxn [[buffer(7)]],
    uint i [[thread_position_in_grid]]) {
    int f = int(i) % hd;
    int h = int(i) / hd;
    int kvh = h / rep;
    int nbm = (maxn + 15) / 16;
    device const float *s = sc + h * (maxn + hd * nbm);
    int nb = (n + 15) / 16;
    float o = 0.0f;
    for (int j = 0; j < nb; j++) {
        float part[16];
        for (int l = 0; l < 16; l++) {
            int t = j * 16 + l;
            float term = 0.0f;
            if (t < n) term = s[t] * float(as_type<half>(vc[(t * nkv + kvh) * hd + f]));
            part[l] = 0.0f + term;
        }
        for (int l = 0; l < 8; l++) part[l] = part[l] + part[l + 8];
        for (int l = 0; l < 4; l++) part[l] = part[l] + part[l + 4];
        float r = (part[0] + part[2]) + (part[1] + part[3]);
        o = o + r;
    }
    out[i] = half(o);
}
#endif
