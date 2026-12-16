#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv) {
    long n = argc > 1 ? atol(argv[1]) : 2000000;
    size_t cap = 64, len = 0;
    char *s = malloc(cap);
    for (long i = 0; i < n; i++) {
        char tmp[64];
        int k = snprintf(tmp, sizeof tmp, "item %ld: %ld;", i, i * 3);
        if (len + (size_t)k + 1 > cap) { while (len + (size_t)k + 1 > cap) cap *= 2; s = realloc(s, cap); }
        memcpy(s + len, tmp, (size_t)k); len += (size_t)k;
    }
    s[len] = 0;
    printf("length %zu, tail %s\n", len, s + len - 20);
    return 0;
}
