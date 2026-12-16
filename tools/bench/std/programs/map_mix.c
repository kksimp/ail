#include "hmap.h"
#include <stdio.h>

int main(int argc, char **argv) {
    long n = argc > 1 ? atol(argv[1]) : 4000000, keys = n / 2 + 1;
    imap m; imap_init(&m, 16);
    long seed = 7, found = 0, hits = 0, removed = 0;
    for (long i = 0; i < n; i++) {
        seed = (seed * 1103515245 + 12345) % 2147483648L;
        long k = (seed >> 4) % keys, op = seed % 4;
        if (op < 2) *imap_put(&m, k, 0) = i;
        else if (op == 2) { int64_t *v = imap_get(&m, k); if (v) { found += *v % 1000; hits++; } }
        else if (imap_del(&m, k)) removed++;
    }
    long sum = 0;
    for (size_t i = 0; i < m.cap; i++) if (m.used[i]) sum += m.keys[i] * 3 + m.vals[i];
    printf("size %zu, hits %ld, found %ld, removed %ld, sum %ld\n", m.len, hits, found, removed, sum);
    return 0;
}
