/* Open-addressing hash tables for the C twins of tools/bench/std: what a C programmer writes when libc
 * has none. Linear probing, power-of-two capacity, grows at 1/2 full, backward-shift deletion.
 * imap: int64 -> int64 (hash: the splitmix64 finaliser). smap: string -> int64 (FNV-1a), keys copied. */
#ifndef STDBENCH_HMAP_H
#define STDBENCH_HMAP_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static inline uint64_t hm_mix(uint64_t x) {
    x ^= x >> 30; x *= 0xbf58476d1ce4e5b9ULL;
    x ^= x >> 27; x *= 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

typedef struct { int64_t *keys; int64_t *vals; uint8_t *used; size_t cap, len; } imap;

static void imap_init(imap *m, size_t cap) {
    m->cap = cap; m->len = 0;
    m->keys = malloc(cap * sizeof(int64_t)); m->vals = malloc(cap * sizeof(int64_t));
    m->used = calloc(cap, 1);
}

static size_t imap_slot(const imap *m, int64_t k) {
    size_t i = hm_mix((uint64_t)k) & (m->cap - 1);
    while (m->used[i] && m->keys[i] != k) i = (i + 1) & (m->cap - 1);
    return i;
}

static void imap_grow(imap *m) {
    imap n; imap_init(&n, m->cap * 2);
    for (size_t i = 0; i < m->cap; i++)
        if (m->used[i]) { size_t j = imap_slot(&n, m->keys[i]); n.used[j] = 1; n.keys[j] = m->keys[i]; n.vals[j] = m->vals[i]; }
    n.len = m->len;
    free(m->keys); free(m->vals); free(m->used);
    *m = n;
}

/* The value slot of k, inserted with `init` when absent. */
static int64_t *imap_put(imap *m, int64_t k, int64_t init) {
    if ((m->len + 1) * 2 > m->cap) imap_grow(m);
    size_t i = imap_slot(m, k);
    if (!m->used[i]) { m->used[i] = 1; m->keys[i] = k; m->vals[i] = init; m->len++; }
    return &m->vals[i];
}

static int64_t *imap_get(const imap *m, int64_t k) {
    size_t i = imap_slot(m, k);
    return m->used[i] ? &m->vals[i] : NULL;
}

static int imap_del(imap *m, int64_t k) {
    size_t i = imap_slot(m, k);
    if (!m->used[i]) return 0;
    size_t mask = m->cap - 1, j = i;
    for (;;) {
        j = (j + 1) & mask;
        if (!m->used[j]) break;
        size_t h = hm_mix((uint64_t)m->keys[j]) & mask;
        /* Move j back to i when its home h is not in the cyclic range (i, j]. */
        if ((j > i && (h <= i || h > j)) || (j < i && (h <= i && h > j))) {
            m->keys[i] = m->keys[j]; m->vals[i] = m->vals[j]; i = j;
        }
    }
    m->used[i] = 0; m->len--;
    return 1;
}

typedef struct { char **keys; size_t *klen; uint64_t *hash; int64_t *vals; size_t cap, len; } smap;

static uint64_t hm_fnv(const char *s, size_t n) {
    uint64_t h = 1469598103934665603ULL;
    for (size_t i = 0; i < n; i++) { h ^= (unsigned char)s[i]; h *= 1099511628211ULL; }
    return h;
}

static void smap_init(smap *m, size_t cap) {
    m->cap = cap; m->len = 0;
    m->keys = calloc(cap, sizeof(char *)); m->klen = malloc(cap * sizeof(size_t));
    m->hash = malloc(cap * sizeof(uint64_t)); m->vals = malloc(cap * sizeof(int64_t));
}

static size_t smap_slot(const smap *m, const char *s, size_t n, uint64_t h) {
    size_t i = h & (m->cap - 1);
    while (m->keys[i] && !(m->hash[i] == h && m->klen[i] == n && memcmp(m->keys[i], s, n) == 0))
        i = (i + 1) & (m->cap - 1);
    return i;
}

static void smap_grow(smap *m) {
    smap n; smap_init(&n, m->cap * 2);
    for (size_t i = 0; i < m->cap; i++)
        if (m->keys[i]) {
            size_t j = m->hash[i] & (n.cap - 1);
            while (n.keys[j]) j = (j + 1) & (n.cap - 1);
            n.keys[j] = m->keys[i]; n.klen[j] = m->klen[i]; n.hash[j] = m->hash[i]; n.vals[j] = m->vals[i];
        }
    n.len = m->len;
    free(m->keys); free(m->klen); free(m->hash); free(m->vals);
    *m = n;
}

static int64_t *smap_put(smap *m, const char *s, size_t n, int64_t init) {
    if ((m->len + 1) * 2 > m->cap) smap_grow(m);
    uint64_t h = hm_fnv(s, n);
    size_t i = smap_slot(m, s, n, h);
    if (!m->keys[i]) {
        m->keys[i] = memcpy(malloc(n + 1), s, n); m->keys[i][n] = 0;
        m->klen[i] = n; m->hash[i] = h; m->vals[i] = init; m->len++;
    }
    return &m->vals[i];
}

static int64_t *smap_get(const smap *m, const char *s, size_t n) {
    size_t i = smap_slot(m, s, n, hm_fnv(s, n));
    return m->keys[i] ? &m->vals[i] : NULL;
}

/* Reads a whole file into a NUL-terminated buffer; *n is its length. */
#include <stdio.h>
static char *read_file(const char *path, size_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)sz + 1);
    if (fread(b, 1, (size_t)sz, f) != (size_t)sz) { perror(path); exit(1); }
    fclose(f); b[sz] = 0; *n = (size_t)sz;
    return b;
}
#endif
