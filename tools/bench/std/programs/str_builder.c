#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct piece { char *s; size_t len; };

int main(int argc, char **argv) {
    long n = argc > 1 ? atol(argv[1]) : 2000000;
    size_t cap = 64, count = 0, total = 0;
    struct piece *parts = malloc(cap * sizeof *parts);
    for (long i = 0; i < n; i++) {
        char tmp[64];
        int k = snprintf(tmp, sizeof tmp, "item %ld: %ld;", i, i * 3);
        if (count == cap) { cap *= 2; parts = realloc(parts, cap * sizeof *parts); }
        parts[count].s = memcpy(malloc((size_t)k), tmp, (size_t)k);
        parts[count].len = (size_t)k;
        count++; total += (size_t)k;
    }
    char *s = malloc(total + 1), *p = s;
    for (size_t i = 0; i < count; i++) { memcpy(p, parts[i].s, parts[i].len); p += parts[i].len; }
    *p = 0;
    printf("length %zu, tail %s\n", total, s + total - 20);
    return 0;
}
