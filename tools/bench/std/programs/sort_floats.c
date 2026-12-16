#include <stdio.h>
#include <stdlib.h>

static int cmp(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

int main(int argc, char **argv) {
    long n = argc > 1 ? atol(argv[1]) : 3000000, seed = 21, chk = 0;
    double *xs = malloc((size_t)n * sizeof(double));
    for (long i = 0; i < n; i++) {
        seed = (seed * 1103515245 + 12345) % 2147483648L;
        xs[i] = (double)(seed % 2000000 - 1000000) / 7.0;
    }
    qsort(xs, (size_t)n, sizeof(double), cmp);
    for (long i = 0; i < n; i += 1000) chk = (chk * 31 + (long)(xs[i] * 1000.0)) % 1000000007;
    printf("floats %ld, first %.4f, last %.4f, check %ld\n", n, xs[0], xs[n - 1], chk);
    return 0;
}
