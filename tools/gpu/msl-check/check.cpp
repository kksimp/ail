// Runs the MSL kernels of std.gpu.quant on the host, one thread number at a time, and compares every output with
// the integer sums of type.bytes.25, written out here from the spec (not from the kernels).
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "q8_0.metal"
#include "q4_0.metal"
#include "q4_k.metal"
#include "q8_0_rows.metal"
#include "q4_0_rows.metal"
#include "q4_k_rows.metal"
#include "q8_0_rows_f.metal"
#include "q6_k.metal"
#include "q5_k.metal"
#include "q3_k.metal"
#include "q2_k.metal"
typedef std::vector<uint8_t> Bytes;
static uint64_t rng = 88172645463325252ull;
static uint8_t rnd() { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return (uint8_t)(rng >> 24); }
static int i8(uint8_t v) { return v < 128 ? v : v - 256; }
// One lane of block_i8(k) for `tokens` tokens of k columns (`acts[t * k + c]`): byte of column c of lane l at (c / 4 * tw + l) * 4 + c % 4.
static Bytes block_i8(const Bytes& acts, int tokens, int k, int tw) {
    Bytes xt(k * tw, 0);
    for (int t = 0; t < tokens; t++) for (int c = 0; c < k; c++) xt[(c / 4 * tw + t) * 4 + c % 4] = acts[t * k + c];
    return xt;
}
static int sc_of(const uint8_t* b, int j, int which) {
    const uint8_t* s = b + 4;
    if (j < 4) return s[j + 4 * which] & 63;
    if (which == 0) return (s[j + 4] & 15) | ((s[j - 4] >> 6) << 4);
    return (s[j + 4] >> 4) | ((s[j] >> 6) << 4);
}
// The 256 weights of a K-format block as ggml's dequantize_row_* loops decode them, scales not applied (Q6_K: q - 32, Q3_K: the
// 3-bit value minus 4 where hmask is clear), for type.bytes.34 and .35.
static void kweights(int fmt, const uint8_t* b, int* y) {
    if (fmt == 3) for (int n = 0; n < 2; n++) { const uint8_t* ql = b + 64 * n; const uint8_t* qh = b + 128 + 32 * n;
        for (int l = 0; l < 32; l++) {
            y[128 * n + l] = ((ql[l] & 15) | (((qh[l] >> 0) & 3) << 4)) - 32;
            y[128 * n + l + 32] = ((ql[l + 32] & 15) | (((qh[l] >> 2) & 3) << 4)) - 32;
            y[128 * n + l + 64] = ((ql[l] >> 4) | (((qh[l] >> 4) & 3) << 4)) - 32;
            y[128 * n + l + 96] = ((ql[l + 32] >> 4) | (((qh[l] >> 6) & 3) << 4)) - 32; } }
    if (fmt == 4) { int u1 = 1, u2 = 2; for (int jj = 0; jj < 4; jj++) { const uint8_t* ql = b + 48 + 32 * jj;
        for (int l = 0; l < 32; l++) { y[64 * jj + l] = (ql[l] & 15) + ((b[16 + l] & u1) ? 16 : 0); y[64 * jj + 32 + l] = (ql[l] >> 4) + ((b[16 + l] & u2) ? 16 : 0); }
        u1 <<= 2; u2 <<= 2; } }
    if (fmt == 5) { int m = 1, o = 0; for (int n = 0; n < 2; n++) { const uint8_t* q = b + 32 + 32 * n; int shift = 0;
        for (int j = 0; j < 4; j++) { for (int half = 0; half < 2; half++) for (int l = 0; l < 16; l++)
            y[o + 16 * half + l] = ((q[16 * half + l] >> shift) & 3) - ((b[16 * half + l] & m) ? 0 : 4);
            o += 32; shift += 2; m <<= 1; } } }
    if (fmt == 6) { int o = 0; for (int n = 0; n < 2; n++) { const uint8_t* q = b + 16 + 32 * n; int shift = 0;
        for (int j = 0; j < 4; j++) { for (int half = 0; half < 2; half++) for (int l = 0; l < 16; l++) y[o + 16 * half + l] = (q[16 * half + l] >> shift) & 3;
            o += 32; shift += 2; } } }
}
// The K formats (fmt 3 Q6_K, 4 Q5_K, 5 Q3_K, 6 Q2_K), the one-row-a-lane kernels only.
static void check_kquants(int& bad, int& total) {
    const int rows = 5, r0 = 1;
    for (int tw : {1, 4, 8, 16}) for (int nb : {1, 3}) for (int fmt = 3; fmt < 7; fmt++) {
        int bsz = fmt == 3 ? 210 : fmt == 4 ? 176 : fmt == 5 ? 110 : 84, k = nb * 256;
        int tokens = tw == 1 ? 1 : tw - 1;
        Bytes w(rows * nb * bsz), acts(tokens * k);
        for (auto& v : w) v = rnd();
        for (auto& v : acts) v = rnd();
        if (tw == 4) for (auto& v : acts) v = (rnd() & 1) ? 0x80 : 0x7f;
        if (tw == 4) for (auto& v : w) v = (rnd() & 1) ? 0xff : 0x00;
        Bytes xt = block_i8(acts, tokens, k, tw);
        int per = (fmt == 3 || fmt == 5) ? 16 : 2;
        int n = (rows - r0) * nb * tw;
        std::vector<long> want(n * per, 0);
        for (int row = r0; row < rows; row++) for (int b = 0; b < nb; b++) for (int l = 0; l < tw; l++) {
            const uint8_t* blk = w.data() + (size_t)(row * nb + b) * bsz;
            const uint8_t* x = l < tokens ? acts.data() + l * k + b * 256 : nullptr;
            int y[256]; kweights(fmt, blk, y);
            size_t rb = (size_t)(row - r0) * nb + b;
            if (fmt == 3 || fmt == 5) { for (int g = 0; g < 16; g++) { long s = 0; for (int t = 0; x && t < 16; t++) s += (long)y[16 * g + t] * i8(x[16 * g + t]); want[(rb * 16 + g) * tw + l] = s; } }
            else { long sumi = 0, summs = 0;
                int groups = fmt == 4 ? 8 : 16, gl = fmt == 4 ? 32 : 16;
                for (int g = 0; g < groups; g++) { long dot = 0, xs = 0;
                    for (int t = 0; x && t < gl; t++) { dot += (long)y[gl * g + t] * i8(x[gl * g + t]); xs += i8(x[gl * g + t]); }
                    int sc = fmt == 4 ? sc_of(blk, g, 0) : (blk[g] & 15), mn = fmt == 4 ? sc_of(blk, g, 1) : (blk[g] >> 4);
                    sumi += sc * dot; summs += mn * xs; }
                want[(rb * 2) * tw + l] = sumi; want[(rb * 2 + 1) * tw + l] = summs; }
        }
        int inb = nb, ir0 = r0, itw = tw;
        std::vector<int> out(n * per, -1);
        int lwc = tw < 4 ? tw : 4;
        for (int i = 0; i < n / lwc; i++) {
            if (fmt == 3) q6_k(w.data(), (const uint*)xt.data(), out.data(), inb, ir0, itw, i);
            if (fmt == 4) q5_k(w.data(), (const uint*)xt.data(), out.data(), inb, ir0, itw, i);
            if (fmt == 5) q3_k(w.data(), (const uint*)xt.data(), out.data(), inb, ir0, itw, i);
            if (fmt == 6) q2_k(w.data(), (const uint*)xt.data(), out.data(), inb, ir0, itw, i);
        }
        for (size_t e = 0; e < out.size(); e++) {
            total++;
            if (out[e] != want[e]) { bad++; if (bad < 10) printf("DIFF fmt %d tw %d nb %d element %zu: got %d want %ld\n", fmt, tw, nb, e, out[e], want[e]); }
        }
    }
}
int main() {
    int bad = 0, total = 0;
    const int rows = 5, r0 = 1;
    for (int tw : {1, 4, 8, 16}) for (int nb : {1, 3}) for (int fmt = 0; fmt < 3; fmt++) {
        int bsz = fmt == 0 ? 18 : fmt == 1 ? 34 : 144, cols = fmt == 2 ? 256 : 32, k = nb * cols;
        int tokens = tw == 1 ? 1 : tw - 1;
        Bytes w(rows * nb * bsz), acts(tokens * k);
        for (auto& v : w) v = rnd();
        for (auto& v : acts) v = rnd();
        if (tw == 4) for (auto& v : acts) v = (rnd() & 1) ? 0x80 : 0x7f;   // the extremes
        if (tw == 4) for (auto& v : w) v = (rnd() & 1) ? 0xff : 0x00;
        Bytes xt = block_i8(acts, tokens, k, tw);
        int n = (rows - r0) * nb * tw;
        int per = fmt == 2 ? 2 : 1;
        std::vector<long> want(n * per, 0);
        for (int row = r0; row < rows; row++) for (int b = 0; b < nb; b++) for (int l = 0; l < tw; l++) {
            const uint8_t* blk = w.data() + (size_t)(row * nb + b) * bsz;
            long s0 = 0, s1 = 0;
            const uint8_t* x = l < tokens ? acts.data() + l * k + b * cols : nullptr;
            for (int c = 0; c < cols && x; c++) {
                int xv = i8(x[c]);
                if (fmt == 0) { int v = c < 16 ? blk[2 + c] & 15 : blk[2 + c - 16] >> 4; s0 += (long)(v - 8) * xv; }
                if (fmt == 1) s0 += (long)i8(blk[2 + c]) * xv;
                if (fmt == 2) { int j = c / 32, ch = j / 2; int v = (j & 1) ? blk[16 + 32 * ch + c % 32] >> 4 : blk[16 + 32 * ch + c % 32] & 15;
                    s0 += (long)sc_of(blk, j, 0) * v * xv; s1 += (long)sc_of(blk, j, 1) * xv; }
            }
            size_t rb = (size_t)(row - r0) * nb + b;
            if (fmt == 2) { want[(rb * 2) * tw + l] = s0; want[(rb * 2 + 1) * tw + l] = s1; } else want[rb * tw + l] = s0;
        }
        int inb = nb, ir0 = r0, itw = tw, irows = rows - r0;
        for (int variant = 0; variant < (fmt == 1 ? 3 : 2); variant++) {
            std::vector<int> out(n * per, -1);
            int threads = variant == 0 ? n : ((irows + RPT - 1) / RPT) * nb;
            for (int i = 0; i < threads; i++) {
                if (variant == 0) {
                    if (fmt == 0) q4_0(w.data(), (const uint*)xt.data(), out.data(), inb, ir0, itw, i);
                    if (fmt == 1) q8_0(w.data(), (const uint*)xt.data(), out.data(), inb, ir0, itw, i);
                    if (fmt == 2) q4_k(w.data(), (const uint*)xt.data(), out.data(), inb, ir0, itw, i);
                } else {
                    if (fmt == 0) q4_0_rows(w.data(), (const uint*)xt.data(), out.data(), inb, ir0, itw, irows, i);
                    if (fmt == 1 && variant == 1) q8_0_rows(w.data(), (const uint*)xt.data(), out.data(), inb, ir0, itw, irows, i);
                    if (fmt == 1 && variant == 2) q8_0_rows_f(w.data(), (const uint*)xt.data(), out.data(), inb, ir0, itw, irows, i);
                    if (fmt == 2) q4_k_rows(w.data(), (const uint*)xt.data(), out.data(), inb, ir0, itw, irows, i);
                }
            }
            for (size_t e = 0; e < out.size(); e++) {
                total++;
                if (out[e] != want[e]) { bad++; if (bad < 10) printf("DIFF variant %d fmt %d tw %d nb %d RPT %d element %zu: got %d want %ld\n", variant, fmt, tw, nb, RPT, e, out[e], want[e]); }
            }
        }
    }
    check_kquants(bad, total);
    printf("%d outputs checked, %d differ\n", total, bad);
    return bad != 0;
}
