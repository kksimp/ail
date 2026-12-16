#include "hmap.h"
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
    size_t n;
    char *text = read_file(argv[argc - 1], &n);
    /* Split into lines (pointers into a copy), then each line into words. */
    size_t cap = 1024, nl = 0;
    char **ls = malloc(cap * sizeof(char *)); size_t *ll = malloc(cap * sizeof(size_t));
    char *p = text, *end = text + n;
    for (;;) {
        char *e = memchr(p, '\n', (size_t)(end - p));
        if (nl == cap) { cap *= 2; ls = realloc(ls, cap * sizeof(char *)); ll = realloc(ll, cap * sizeof(size_t)); }
        ls[nl] = p; ll[nl] = e ? (size_t)(e - p) : (size_t)(end - p); nl++;
        if (!e) break;
        p = e + 1;
    }
    long words = 0, joined = 0;
    size_t wcap = 64; char **ws = malloc(wcap * sizeof(char *)); size_t *wl = malloc(wcap * sizeof(size_t));
    char *buf = malloc(n + 1);
    for (size_t i = 0; i < nl; i++) {
        size_t nw = 0; char *q = ls[i], *qe = ls[i] + ll[i];
        for (;;) {
            char *s = memchr(q, ' ', (size_t)(qe - q));
            if (nw == wcap) { wcap *= 2; ws = realloc(ws, wcap * sizeof(char *)); wl = realloc(wl, wcap * sizeof(size_t)); }
            ws[nw] = q; wl[nw] = s ? (size_t)(s - q) : (size_t)(qe - q); nw++;
            if (!s) break;
            q = s + 1;
        }
        words += (long)nw;
        size_t o = 0;
        for (size_t k = 0; k < nw; k++) { if (k) buf[o++] = ','; memcpy(buf + o, ws[k], wl[k]); o += wl[k]; }
        joined += (long)o;
    }
    char *again = malloc(n + 1); size_t o = 0;
    for (size_t i = 0; i < nl; i++) { if (i) again[o++] = '\n'; memcpy(again + o, ls[i], ll[i]); o += ll[i]; }
    printf("lines %zu, words %ld, joined %ld, same %s\n", nl, words, joined, o == n ? "true" : "false");
    return 0;
}
