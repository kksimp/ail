#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    FILE *f = fopen(argv[argc - 1], "r");
    if (!f) return 1;
    char *line = NULL; size_t cap = 0; ssize_t k;
    long lines = 0, chars = 0, longest = 0;
    while ((k = getline(&line, &cap, f)) > 0) {
        if (line[k - 1] == '\n') k--;
        lines++; chars += k; if (k > longest) longest = k;
    }
    printf("lines %ld, chars %ld, longest %ld\n", lines, chars, longest);
    return 0;
}
