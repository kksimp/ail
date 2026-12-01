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

// RoPE (`rope_qkv_f32` of layer32.h) and the scores (`attn_scores_f32` of ops32.h) in one kernel, the grid and threadgroups of the
// scores: a thread rotates the query numbers it multiplies, and the threads at the new position `n - 1` rotate its key from `qkv`
// (rounded to half, as the cache holds it) instead of reading the cache; those of the first query head of each key head also write
// the new key and value to the caches. The same expressions in the same order: the bits of the two jobs, one dispatch fewer.
// `hd` is a multiple of 16.
#ifdef __METAL_VERSION__
kernel void attn_scores_rope_h(
    device const float *qkv [[buffer(0)]],
    device const float *cs [[buffer(1)]],
    device const float *sn [[buffer(2)]],
    device ushort *kc [[buffer(3)]],
    device ushort *vc [[buffer(4)]],
    device const float *bias [[buffer(5)]],
    device float *sc [[buffer(6)]],
    constant int &n [[buffer(7)]],
    constant int &nkv [[buffer(8)]],
    constant int &rep [[buffer(9)]],
    constant int &hd [[buffer(10)]],
    constant int &maxn [[buffer(11)]],
    constant int &scale_bits [[buffer(12)]],
    constant int &nh [[buffer(13)]],
    constant int &has_bias [[buffer(14)]],
    uint lid [[thread_position_in_threadgroup]],
    uint gid [[threadgroup_position_in_grid]]) {
    threadgroup float tp[64];
    int blocks = (n + 3) / 4;
    int h = int(gid) / blocks;
    int t = (int(gid) % blocks) * 4 + int(lid) / 16;
    int l = int(lid) % 16;
    int kvh = h / rep;
    int half_ = hd / 2;
    int w = nkv * hd;
    int pos = n - 1;
    float acc = 0.0f;
    if (t < n) {
        int b = h * hd;
        int kb = nh * hd + kvh * hd;
        for (int j = l; j < hd; j += 16) {
            int jj = j < half_ ? j : j - half_;
            float a = qkv[b + jj];
            float c = qkv[b + jj + half_];
            if (has_bias != 0) {
                a = a + bias[b + jj];
                c = c + bias[b + jj + half_];
            }
            float r0 = a * cs[jj] - c * sn[jj];
            float r1 = c * cs[jj] + a * sn[jj];
            float qv = j < half_ ? r0 : r1;
            float kv;
            if (t == pos) {
                float ka = qkv[kb + jj];
                float kd = qkv[kb + jj + half_];
                if (has_bias != 0) {
                    ka = ka + bias[kb + jj];
                    kd = kd + bias[kb + jj + half_];
                }
                float k0 = ka * cs[jj] - kd * sn[jj];
                float k1 = kd * cs[jj] + ka * sn[jj];
                half hk = half(j < half_ ? k0 : k1);
                kv = float(hk);
                if (h % rep == 0) {
                    float v = qkv[kb + w + j];
                    if (has_bias != 0) v = v + bias[kb + w + j];
                    kc[pos * w + kvh * hd + j] = as_type<ushort>(hk);
                    vc[pos * w + kvh * hd + j] = as_type<ushort>(half(v));
                }
            } else {
                kv = float(as_type<half>(kc[(t * nkv + kvh) * hd + j]));
            }
            acc = acc + qv * kv;
        }
    }
    tp[lid] = acc;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (l == 0 && t < n) {
        float p[16];
        for (int k = 0; k < 16; k++) p[k] = tp[lid + k];
        for (int k = 0; k < 8; k++) p[k] = p[k] + p[k + 8];
        for (int k = 0; k < 4; k++) p[k] = p[k] + p[k + 4];
        float r = (p[0] + p[2]) + (p[1] + p[3]);
        sc[h * (maxn + hd * ((maxn + 15) / 16)) + t] = r * as_type<float>(scale_bits);
    }
}
#endif
