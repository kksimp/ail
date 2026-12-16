#include "hmap.h"
#include <stdio.h>

int main(int argc, char **argv) {
    long n = argc > 1 ? atol(argv[1]) : 1000000, total = 0, big = 0;
    imap m; imap_init(&m, 16);
    for (long i = 0; i < n; i++) *imap_put(&m, i * 7 + 3, 0) = i;
    for (int r = 0; r < 20; r++)
        for (size_t i = 0; i < m.cap; i++)
            if (m.used[i]) { total += m.keys[i] * 3 + m.vals[i]; if (m.vals[i] > n / 2) big++; }
    printf("entries %zu, total %ld, big %ld\n", m.len, total, big);
    return 0;
}
