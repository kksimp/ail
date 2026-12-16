#include "hmap.h"
#include <stdio.h>

int main(int argc, char **argv) {
    size_t n;
    char *data = read_file(argv[argc - 1], &n);
    long lines = 0;
    for (size_t i = 0; i < n; i++) if (data[i] == '\n') lines++;
    printf("bytes %zu, lines %ld\n", n, lines);
    return 0;
}
