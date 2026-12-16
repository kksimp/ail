#include "hmap.h"
#include <stdio.h>

int main(int argc, char **argv) {
    long n = argc > 1 ? atol(argv[1]) : 2000000, seed = 9, hits = 0, shits = 0;
    imap ints; imap_init(&ints, 16);
    smap strs; smap_init(&strs, 16);
    char key[32];
    for (long i = 0; i < n; i++) {
        seed = (seed * 1103515245 + 12345) % 2147483648L;
        imap_put(&ints, seed % (n * 4), 0);
        if (i % 4 == 0) { int k = snprintf(key, sizeof key, "w%ld", seed % (n * 2)); smap_put(&strs, key, (size_t)k, 0); }
    }
    for (long i = 0; i < n; i++) {
        seed = (seed * 1103515245 + 12345) % 2147483648L;
        if (imap_get(&ints, seed % (n * 4))) hits++;
        if (i % 4 == 0) { int k = snprintf(key, sizeof key, "w%ld", seed % (n * 2)); if (smap_get(&strs, key, (size_t)k)) shits++; }
    }
    printf("ints %zu, hits %ld, strs %zu, hits %ld\n", ints.len, hits, strs.len, shits);
    return 0;
}
