#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

int main(int argc, char **argv) {
    long n = argc > 1 ? atol(argv[1]) : 5000000;
    const char *tmp = getenv("TMPDIR");
    char p[4096];
    snprintf(p, sizeof p, "%s/stdbench-write-c.txt", tmp && *tmp ? tmp : "/tmp");
    FILE *f = fopen(p, "w");
    if (!f) return 1;
    for (long i = 0; i < n; i++) fprintf(f, "%ld,%ld,name%ld\n", i, i * 7, i % 100);
    fclose(f);
    struct stat st;
    stat(p, &st);
    remove(p);
    printf("lines %ld, bytes %lld\n", n, (long long)st.st_size);
    return 0;
}
