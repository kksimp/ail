#include "hmap.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    size_t len;
    char *p = read_file(argv[argc - 1], &len), *end = p + len;
    long isum = 0, n = 0;
    double fsum = 0;
    while (p < end) {
        char *q;
        isum += strtol(p, &q, 10);
        fsum += strtod(q, &q);
        n++;
        p = q + 1;
    }
    printf("lines %ld, int sum %ld, float sum %.3f\n", n, isum, fsum);
    return 0;
}
