#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    long n = argc > 1 ? atol(argv[1]) : 3000000;
    long total = 0;
    char a[32], b[64];
    for (long i = 0; i < n; i++) {
        long x = i * 7919 % 1000003 - 500000;
        total += snprintf(a, sizeof a, "%ld", x);
        total += snprintf(b, sizeof b, "%.3f", (double)x / 7.0);
    }
    printf("total %ld, last %s %s\n", total, a, b);
    return 0;
}
