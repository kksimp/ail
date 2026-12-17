#include "hmap.h"
#include <stdio.h>

int main(int argc, char **argv) {
    long n = argc > 1 ? atol(argv[1]) : 1000000, seed = 5;
    imap a; imap_init(&a, 16);
    smap b; smap_init(&b, 16);
    char key[32];
    for (long i = 0; i < n; i++) {
        seed = (seed * 3877 + 29573) % 139968;
        (*imap_put(&a, seed % 50021, 0))++;
        int k = snprintf(key, sizeof key, "key%ld", seed % 20011);
        (*smap_put(&b, key, (size_t)k, 0))++;
    }
    long sq = 0, sq2 = 0;
    for (size_t i = 0; i < a.cap; i++) if (a.used[i]) sq += a.vals[i] * a.vals[i] + a.keys[i] % 7;
    for (size_t i = 0; i < b.cap; i++) if (b.keys[i]) sq2 += b.vals[i] * b.vals[i] + (long)b.klen[i];
    printf("int keys %zu, check %ld\n", a.len, sq);
    printf("str keys %zu, check %ld\n", b.len, sq2);
    return 0;
}
