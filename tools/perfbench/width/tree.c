// Object-layout model of a GC heap: header word(s) + fields. Variants:
//   P64: 64-bit pointers;  P32: 32-bit offsets from the heap base, scaled by 8 (32 GB reach).
//   HDR: header bytes per object (8 = AIL today, 4 = squeezed, 0 = none).
// Workload 1: binarytrees with struct nodes (natural code, not index lists).
// Workload 2: a list of pointers to 4-word objects, scanned repeatedly (gcchurn-like lists).
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#ifndef P32
typedef uint64_t ref;
#define DEREF(r) ((char *)(uintptr_t)(r))
#define MKREF(p) ((ref)(uintptr_t)(p))
#else
typedef uint32_t ref;
static char *heap_base;
#define SH (HDR == 4 ? 2 : 3)
#define DEREF(r) ((char *)((uint64_t)(r) << SH))  /* zero-based: the heap sits below 2^(32+SH) */
#define MKREF(p) ((ref)((uint64_t)(p) >> SH))
#endif
#ifndef HDR
#define HDR 8
#endif
static char *heap, *top;
static inline char *alloc(size_t n) {
    size_t al = (HDR == 4) ? 3 : 7;
    size_t sz = (HDR + n + al) & ~al;
    char *p = top; top += sz;
    if (HDR >= 4) { uint32_t h = (uint32_t)n; memcpy(p, &h, 4); top = top; }   // the header's size/kind word
    return p + HDR;
}
typedef struct { ref l, r; } node;
__attribute__((noinline)) static ref make(int d) {
    node *n = (node *)alloc(sizeof(node));
    if (d == 0) { n->l = 0; n->r = 0; }
    else { ref a = make(d - 1); ref b = make(d - 1); n->l = a; n->r = b; }
    return MKREF(n);
}
__attribute__((noinline)) static long check(ref x) {
    node *n = (node *)DEREF(x);
    if (n->l == 0) return 1;
    return 1 + check(n->l) + check(n->r);
}
int main(int argc, char **argv) {
    int mode = atoi(argv[1]);
    size_t cap = (size_t)3 << 30;
#ifdef P32
    heap = mmap((void *)0x100000000ull, cap, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
#else
    heap = mmap(0, cap, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
#endif
    long t = 0;
    if (mode == 1) {
        int maxd = argc > 2 ? atoi(argv[2]) : 20;
        for (int d = 4; d <= maxd; d += 2) {
            int iters = 1 << (maxd - d + 4);
            for (int i = 0; i < iters; i++) { top = heap; t += check(make(d)); }
        }
        top = heap; ref longlived = make(maxd); t += check(longlived);
    } else {
        int n = argc > 2 ? atoi(argv[2]) : 4000000;
        top = heap;
        ref *xs = (ref *)alloc(sizeof(ref) * n);
        for (int i = 0; i < n; i++) { uint64_t *o = (uint64_t *)alloc(32); o[0] = i; o[1] = i * 3; xs[i] = MKREF(o); }
        for (int k = 0; k < 20; k++)
            for (int i = 0; i < n; i++) { int j = (int)(((uint64_t)i * 40503u + k) % n); t += ((uint64_t *)DEREF(xs[j]))[1]; }
    }
    printf("%ld %zu MB\n", t, (size_t)(top - heap) >> 20);
    return 0;
}
