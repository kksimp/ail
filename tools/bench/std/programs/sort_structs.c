#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { long key; char *name; } rec;

static int cmp(const void *a, const void *b) {
    const rec *x = a, *y = b;
    if (x->key != y->key) return x->key < y->key ? -1 : 1;
    return strcmp(x->name, y->name);
}

int main(int argc, char **argv) {
    long n = argc > 1 ? atol(argv[1]) : 1000000, seed = 33, chk = 0;
    rec *rs = malloc((size_t)n * sizeof(rec));
    char tmp[32];
    for (long i = 0; i < n; i++) {
        seed = (seed * 1103515245 + 12345) % 2147483648L;
        snprintf(tmp, sizeof tmp, "n%ld", (seed >> 8) % 100000);
        rs[i].key = seed % 1000; rs[i].name = strdup(tmp);
    }
    qsort(rs, (size_t)n, sizeof(rec), cmp);
    for (long i = 0; i < n; i += 100) chk = (chk * 31 + rs[i].key + (long)strlen(rs[i].name)) % 1000000007;
    printf("records %ld, first %ld %s, last %ld %s, check %ld\n", n, rs[0].key, rs[0].name, rs[n - 1].key, rs[n - 1].name, chk);
    return 0;
}
