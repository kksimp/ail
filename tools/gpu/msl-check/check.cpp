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
    printf("%d outputs checked, %d differ\n", total, bad);
    return bad != 0;
}
