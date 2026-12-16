#include "hmap.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
    size_t n;
    char *text = read_file(argv[argc - 1], &n);
    char *up = malloc(n + 1), *lo = malloc(n + 1);
    long total = 0, trimmed = 0, starts = 0;
    char *p = text, *end = text + n;
    while (p < end) {
        char *e = memchr(p, '\n', (size_t)(end - p));
        if (!e) e = end;
        char *a = p, *b = e;
        while (a < b && isspace((unsigned char)*a)) a++;
        while (b > a && isspace((unsigned char)b[-1])) b--;
        size_t k = (size_t)(b - a);
        for (size_t i = 0; i < k; i++) { up[i] = (char)toupper((unsigned char)a[i]); lo[i] = (char)tolower((unsigned char)a[i]); }
        trimmed += (long)((e - p) - (long)k);
        total += (long)(2 * k);
        if (k >= 4 && memcmp(up, "THE ", 4) == 0) starts++;
        p = e + 1;
    }
    printf("total %ld, trimmed %ld, starts %ld\n", total, trimmed, starts);
    return 0;
}
