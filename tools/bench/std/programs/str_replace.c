#define _GNU_SOURCE
#include "hmap.h"
#include <stdio.h>
#include <string.h>

static long count(const char *s, size_t n, const char *w) {
    size_t k = strlen(w); long c = 0; const char *p = s, *e = s + n;
    while ((p = memmem(p, (size_t)(e - p), w, k))) { c++; p += k; }
    return c;
}

int main(int argc, char **argv) {
    size_t n;
    char *text = read_file(argv[argc - 1], &n);
    long c = count(text, n, "the");
    char *out = malloc(n + 1); size_t o = 0;
    const char *p = text, *e = text + n, *q;
    while ((q = memmem(p, (size_t)(e - p), "the", 3))) {
        memcpy(out + o, p, (size_t)(q - p)); o += (size_t)(q - p);
        memcpy(out + o, "THE", 3); o += 3; p = q + 3;
    }
    memcpy(out + o, p, (size_t)(e - p)); o += (size_t)(e - p);
    long m = count(out, o, "THE");
    const char *f = memmem(text, n, "Mallory", 7);
    long last = -1;
    for (const char *r = text; (r = memmem(r, (size_t)(e - r), "weather", 7)); r++) last = r - text;
    printf("the %ld, THE %ld, length %zu, first %ld, last %ld\n", c, m, o, f ? (long)(f - text) : -1L, last);
    return 0;
}
