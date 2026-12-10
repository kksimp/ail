// The weights' step of the float batched product of prefill in a GGUF K format (std.gpu.55): `wp_kweights` is `mf_kweights`
// of gemmf.h (`MF_FMT` 4 Q4_K or 6 Q6_K, the file's blocks as they are on the device), the same 16 numbers to the bit, with
// fewer instructions (`MF_WPACK` 1, the default; `AIL_GPU_WPACK=0` keeps `mf_kweights`). No division or remainder (the
// columns are unsigned, so shifts and masks), whole 16-byte loads where the block allows them, and each nibble turned into a
// number by its exponent (`0x4B000000 | q` is 2^23 + q as a float, exact).
//
// Q4_K: a block of 144 bytes starts 16-byte aligned (a row is `cols / 256` blocks, from a 16-byte aligned buffer), so its
// 16 bytes of d, dmin and scales are one load and the 16 bytes of the thread's nibbles another. Q6_K: a block of 210 bytes is
// only 2-byte aligned, so the 16 bytes of `ql` and of `qh` are each five aligned 4-byte loads, shifted by 0 or 16 bits as one
// 64-bit shift a word (in place of 16 byte loads each).

// 2^23 + the low byte of `b` (at most 255) as a float, minus `off`: exact, as `float(b) - off` for small integers.
static inline float wp_num(uint b, float off) {
    return as_type<float>(0x4B000000u | b) - off;
}

// The 16 bytes at `p` (2-byte aligned) as 4 words: five aligned words, each output word a 64-bit shift of two of them.
static inline uint4 wp_load16_a2(device const uchar *p) {
    ulong a = ulong(p);
    device const uint *w = (device const uint *)(p - (a & 3ul));
    uint s = uint(a & 3ul) * 8u;
    uint w0 = w[0], w1 = w[1], w2 = w[2], w3 = w[3], w4 = w[4];
    return uint4(uint(((ulong(w1) << 32) | ulong(w0)) >> s), uint(((ulong(w2) << 32) | ulong(w1)) >> s),
        uint(((ulong(w3) << 32) | ulong(w2)) >> s), uint(((ulong(w4) << 32) | ulong(w3)) >> s));
}

// Q4_K: the 16 weights of the nibbles at bit `sh` (0 or 4) of each byte of `q`, `d` times the nibble minus `m`. The nibble of
// byte b of a word (bits 8 b + sh ..) is masked in place: a number 2^(8 b + sh) times the nibble, so its scale is
// d / 2^(8 b + sh) (exact, a power of two), and d * nibble is the same product. Also the pipelined `gemm_c16`'s.
static inline void wp_q4(uint4 q, float d, float m, uint sh, thread float *v) {
    uint m0 = 15u << sh, m1 = 0xF00u << sh, m2 = 0xF0000u << sh, m3 = 0xF000000u << sh;
    float p = as_type<float>((127u - sh) << 23);
    float d0 = d * p, d1 = d0 * 0.00390625f, d2 = d1 * 0.00390625f, d3 = d2 * 0.00390625f;
    for (int e = 0; e < 4; e++) {
        uint w = q[e];
        // bytes 0 and 1 by their exponent (2^23 + the masked bits, under 2^23), bytes 2 and 3 converted (bits 20 to 27 reach
        // the exponent's)
        v[4 * e] = fma(d0, as_type<float>((w & m0) | 0x4B000000u) - 8388608.0f, -m);
        v[4 * e + 1] = fma(d1, as_type<float>((w & m1) | 0x4B000000u) - 8388608.0f, -m);
        v[4 * e + 2] = fma(d2, float(w & m2), -m);
        v[4 * e + 3] = fma(d3, float(w & m3), -m);
    }
}

// Q6_K: the 16 weights of `ql` (16 bytes, the nibbles at bit 4 (k / 2)) and `qh` (bits 2 k, 2 k + 1), `sc` times q - 32. Byte
// b of a word of 6-bit numbers is masked in place, as for Q4_K: 2^(8 b) (q - 32) exact, times sc / 2^(8 b).
static inline void wp_q6(uint4 ql, uint4 qh, uint k, float sc, thread float *v) {
    uint qs = 4u * (k >> 1);
    float s1 = sc * 0.00390625f, s2 = s1 * 0.00390625f, s3 = s2 * 0.00390625f;
    for (int e = 0; e < 4; e++) {
        uint q = ((ql[e] >> qs) & 0x0F0F0F0Fu) | (((qh[e] >> (2u * k)) << 4) & 0x30303030u);
        v[4 * e] = sc * (as_type<float>((q & 0x3Fu) | 0x4B000000u) - 8388640.0f);
        v[4 * e + 1] = s1 * (as_type<float>((q & 0x3F00u) | 0x4B000000u) - 8396800.0f);
        v[4 * e + 2] = s2 * (as_type<float>((q & 0x3F0000u) | 0x4B000000u) - 10485760.0f);
        v[4 * e + 3] = s3 * (float(q & 0x3F000000u) - 536870912.0f);
    }
}

static inline void wp_kweights(device const uchar *rp, int k0, int hh, bool in, thread float *v) {
    uint uk = uint(k0);
    uint uh = uint(hh);
#if MF_FMT == 4
    device const uchar *bp = rp + ulong(uk >> 8) * 144ul;
    uint4 h = *(device const uint4 *)bp;
    uint j = (uk >> 5) & 7u;
    uint k = (j & 3u) * 8u;
    uint sj, mj;
    if (j < 4u) {
        sj = (h.y >> k) & 63u;
        mj = (h.z >> k) & 63u;
    } else {
        sj = ((h.w >> k) & 15u) | (((h.y >> (k + 6u)) & 3u) << 4);
        mj = ((h.w >> (k + 4u)) & 15u) | (((h.z >> (k + 6u)) & 3u) << 4);
    }
    float d = float(as_type<half>(ushort(h.x & 0xFFFFu))) * float(sj);
    float m = float(as_type<half>(ushort(h.x >> 16))) * float(mj);
    // a row past the matrix's: all zeros, as `mf_kweights`
    d = in ? d : 0.0f;
    m = in ? m : 0.0f;
    uint4 q = *(device const uint4 *)(bp + 16ul + ulong(32u * (j >> 1) + 16u * uh));
    wp_q4(q, d, m, (j & 1u) * 4u, v);
#else
    device const uchar *bp = rp + ulong(uk >> 8) * 210ul;
    uint i = uk & 255u;
    uint n = i >> 7;
    uint k = (i >> 5) & 3u;
    device const ushort *hp = (device const ushort *)bp;
    float d = float(as_type<half>(hp[104]));
    // the scales of the thread's two halves of 16 (`hh` 0 and 1) are neighbouring bytes
    uint sp = uint(hp[96u + 4u * n + k]);
    float sc = in ? d * float(as_type<char>(uchar((sp >> (8u * uh)) & 0xFFu))) : 0.0f;
    uint4 ql = wp_load16_a2(bp + ulong(64u * n + 32u * (k & 1u) + 16u * uh));
    uint4 qh = wp_load16_a2(bp + ulong(128u + 32u * n + 16u * uh));
    wp_q6(ql, qh, k, sc, v);
#endif
}
