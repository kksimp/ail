// Runs every `vrun` sequence (native.vec.15) against a scalar count, with the 32 bytes of each range ending
// at the last byte of a page whose next page can't be read: a read past the 32 bytes is a fault.
// For each kind and element size: every place of the first element that fails (0 .. W, W = none), a second
// failing element after it, and for value tests a value whose low bytes match an element (the count is of
// whole elements).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

typedef long (*run_fn)(void *, long, long);
#define D(k, l) long vrun_##k##_##l(void *, long, long);
#define ROW(k) D(k, 0) D(k, 1) D(k, 2) D(k, 3)
ROW(0) ROW(1) ROW(2) ROW(3)
#define F(k) {(run_fn)vrun_##k##_0, (run_fn)vrun_##k##_1, (run_fn)vrun_##k##_2, (run_fn)vrun_##k##_3}
static run_fn fns[4][4] = {F(0), F(1), F(2), F(3)};

static uint64_t rs = 88172645463325252ull;
static uint64_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return rs; }

// 32 readable bytes that end where an unreadable page starts.
static uint8_t *edge(void) {
    long pg = sysconf(_SC_PAGESIZE);
    uint8_t *m = mmap(0, 2 * pg, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (m == MAP_FAILED || mprotect(m + pg, pg, PROT_NONE) != 0) { perror("mmap"); exit(2); }
    return m + pg - 32;
}
static uint64_t get(const uint8_t *p, int w, int k) { uint64_t v = 0; memcpy(&v, p + (long)k * w, w); return v; }
static void put(uint8_t *p, int w, int k, uint64_t v) { memcpy(p + (long)k * w, &v, w); }

int main(void) {
    uint8_t *a = edge(), *b = edge();
    long checks = 0, bad = 0;
    for (int kind = 0; kind < 4; kind++)
        for (int lg = 0; lg < 4; lg++) {
            int w = 1 << lg, n = 32 / w;
            uint64_t mask = w == 8 ? ~0ull : (1ull << (8 * w)) - 1;
            for (int stop = 0; stop <= n; stop++)
                for (int rep = 0; rep < 64; rep++) {
                    uint64_t c = rnd() & mask;
                    int later = stop + 1 + (int)(rnd() % 4);
                    // The base moves so that `p` is not always 0: the ranges still end at the page's end.
                    long p = (long)(rnd() % 3);
                    for (int k = 0; k < n; k++) {
                        uint64_t x = rnd() & mask, y;
                        int fails = k == stop || k == later;
                        if (kind == 0) y = fails ? x ^ (1ull << (rnd() % (8 * w))) : x;       // pass: equal
                        else if (kind == 1) y = fails ? x : x ^ (1ull << (rnd() % (8 * w)));  // pass: different
                        else if (kind == 2) { x = fails ? c ^ (1ull << (rnd() % (8 * w))) : c; y = 0; } // pass: is c
                        else { x = fails ? c : c ^ (1ull << (rnd() % (8 * w))); y = 0; }      // pass: is not c
                        put(a, w, k, x);
                        put(b, w, k, y);
                    }
                    long want = 0;
                    while (want < n) {
                        uint64_t x = get(a, w, (int)want), y = get(b, w, (int)want);
                        int pass = kind == 0 ? x == y : kind == 1 ? x != y : kind == 2 ? x == c : x != c;
                        if (!pass) break;
                        want++;
                    }
                    long got = kind < 2 ? fns[kind][lg](a - p * w, (long)(b - p * w), p)
                                        : fns[kind][lg](a - p * w, (long)c, p);
                    checks++;
                    if (got != want) {
                        if (bad < 10) printf("kind %d size %d stop %d: got %ld, want %ld\n", kind, w, stop, got, want);
                        bad++;
                    }
                }
        }
    if (bad) { printf("VEXIT RED (%ld of %ld)\n", bad, checks); return 1; }
    printf("VEXIT GREEN (%ld checks)\n", checks);
    return 0;
}
