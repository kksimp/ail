// Runs the MSL kernels of std.gpu.quant on the host, one thread number at a time, and compares every output with
// the integer sums of type.bytes.25, written out here from the spec (not from the kernels).
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "q8_0.metal"
#include "q4_0.metal"
#include "q4_k.metal"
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
        std::vector<int> out(n * (fmt == 2 ? 2 : 1), -1);
        int inb = nb, ir0 = r0, itw = tw;
        for (int i = 0; i < n; i++) {
            if (fmt == 0) q4_0(w.data(), (const uint*)xt.data(), out.data(), inb, ir0, itw, i);
            if (fmt == 1) q8_0(w.data(), (const uint*)xt.data(), out.data(), inb, ir0, itw, i);
            if (fmt == 2) q4_k(w.data(), (const uint*)xt.data(), out.data(), inb, ir0, itw, i);
        }
        for (int row = r0; row < rows; row++) for (int b = 0; b < nb; b++) for (int l = 0; l < tw; l++) {
            const uint8_t* blk = w.data() + (size_t)(row * nb + b) * bsz;
            long s0 = 0, s1 = 0;
            for (int t = l; t == l && t < tw; t++) {
                const uint8_t* x = l < tokens ? acts.data() + l * k + b * cols : nullptr;
                for (int c = 0; c < cols && x; c++) {
                    int xv = i8(x[c]);
                    if (fmt == 0) { int v = c < 16 ? blk[2 + c] & 15 : blk[2 + c - 16] >> 4; s0 += (long)(v - 8) * xv; }
                    if (fmt == 1) s0 += (long)i8(blk[2 + c]) * xv;
                    if (fmt == 2) { int j = c / 32, ch = j / 2; int v = (j & 1) ? blk[16 + 32 * ch + c % 32] >> 4 : blk[16 + 32 * ch + c % 32] & 15;
                        s0 += (long)sc_of(blk, j, 0) * v * xv; s1 += (long)sc_of(blk, j, 1) * xv; }
                }
            }
            size_t rb = (size_t)(row - r0) * nb + b;
            int got0 = fmt == 2 ? out[(rb * 2) * tw + l] : out[rb * tw + l];
            total++;
            if (got0 != s0) { bad++; if (bad < 10) printf("DIFF fmt %d tw %d nb %d row %d b %d lane %d: got %d want %ld\n", fmt, tw, nb, row, b, l, got0, s0); }
            if (fmt == 2) { total++; int got1 = out[(rb * 2 + 1) * tw + l]; if (got1 != s1) { bad++; if (bad < 10) printf("DIFF summs tw %d lane %d: got %d want %ld\n", tw, l, got1, s1); } }
        }
    }
    printf("%d outputs checked, %d differ\n", total, bad);
    return bad != 0;
}
