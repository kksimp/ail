/* binarytrees with List-like index arrays: W64 fixed int64, W32 fixed int32, AD adaptive (width tag tested at
   every access, range check at every store), ADV adaptive with the functions versioned on the tag (one test
   per call tree; stores keep their range check). */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
typedef struct { int w; void *d; long n; } list;
static list L, R;
static void widen(list *x) {
    int64_t *d = malloc(x->n * 8);
    for (long i = 0; i < x->n; i++) d[i] = ((int32_t *)x->d)[i];
    x->d = d; x->w = 8;
}
#if defined(W64)
#define GET(x, i) (((int64_t *)(x).d)[i])
#define SET(x, i, v) (((int64_t *)(x).d)[i] = (v))
#elif defined(W32)
#define GET(x, i) ((long)((int32_t *)(x).d)[i])
#define SET(x, i, v) (((int32_t *)(x).d)[i] = (int32_t)(v))
#else
static inline long get(list *x, long i) { return x->w == 4 ? ((int32_t *)x->d)[i] : ((int64_t *)x->d)[i]; }
static inline void set(list *x, long i, long v) {
    if (x->w == 4) { if (v == (int32_t)v) { ((int32_t *)x->d)[i] = (int32_t)v; return; } widen(x); }
    ((int64_t *)x->d)[i] = v;
}
#define GET(x, i) get(&(x), i)
#define SET(x, i, v) set(&(x), i, v)
#endif
static long used;
static long make(int depth) {
    long node = used++;
    SET(L, node, -1); SET(R, node, -1);
    if (depth > 0) { long l = make(depth - 1); long r = make(depth - 1); SET(L, node, l); SET(R, node, r); }
    return node;
}
#ifdef ADV
/* the versioned check: a clone per width, picked once */
static long long check4(long node) {
    int32_t *l = L.d, *r = R.d;
    if (l[node] < 0) return 1;
    return 1 + check4(l[node]) + check4(r[node]);
}
static long long check8(long node) {
    int64_t *l = L.d, *r = R.d;
    if (l[node] < 0) return 1;
    return 1 + check8(l[node]) + check8(r[node]);
}
static long long check(long node) { return L.w == 4 && R.w == 4 ? check4(node) : check8(node); }
#else
static long long check(long node) {
    if (GET(L, node) < 0) return 1;
    return 1 + check(GET(L, node)) + check(GET(R, node));
}
#endif
int main(int argc, char **argv) {
    int max_depth = argc > 1 ? atoi(argv[1]) : 12, min_depth = 4;
    long cap = 1L << (max_depth + 2);
#if defined(W64)
    int w = 8;
#else
    int w = 4;
#endif
    L = (list){w, malloc(cap * 8), cap}; R = (list){w, malloc(cap * 8), cap};
    for (int d = min_depth; d <= max_depth; d += 2) {
        long long iters = 1LL << (max_depth - d + min_depth), total = 0;
        for (long long t = 0; t < iters; t++) { used = 0; long root = make(d); total += check(root); }
        printf("%lld trees of depth %d check: %lld\n", iters, d, total);
    }
    return 0;
}
