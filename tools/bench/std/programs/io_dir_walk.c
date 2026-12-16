#define _XOPEN_SOURCE 700
#include <ftw.h>
#include <stdio.h>
#include <string.h>

static long files, txt, total;

static int visit(const char *p, const struct stat *st, int kind, struct FTW *ftw) {
    (void)ftw;
    if (kind == FTW_F) {
        files++; total += (long)st->st_size;
        size_t k = strlen(p);
        if (k >= 4 && strcmp(p + k - 4, ".txt") == 0) txt++;
    }
    return 0;
}

int main(int argc, char **argv) {
    nftw(argv[argc - 1], visit, 32, FTW_PHYS);
    printf("files %ld, txt %ld, bytes %ld\n", files, txt, total);
    return 0;
}
