#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    long n = argc > 1 ? atol(argv[1]) : 4000;
    const char *tmp = getenv("TMPDIR");
    char p[4096];
    snprintf(p, sizeof p, "%s/stdbench-binary-c.bin", tmp && *tmp ? tmp : "/tmp");
    static unsigned char buf[65536];
    for (int j = 0; j < 65536; j++) buf[j] = (unsigned char)(j * 31 % 256);
    FILE *f = fopen(p, "wb");
    if (!f) return 1;
    for (long i = 0; i < n; i++) {
        buf[0] = (unsigned char)(i % 256); buf[1] = (unsigned char)(i / 256 % 256);
        fwrite(buf, 1, sizeof buf, f);
    }
    fclose(f);
    f = fopen(p, "rb");
    long total = 0, sum = 0; size_t k;
    while ((k = fread(buf, 1, sizeof buf, f)) > 0) { total += (long)k; sum += buf[0] + buf[1] * 256 + buf[k - 1]; }
    fclose(f);
    remove(p);
    printf("bytes %ld, check %ld\n", total, sum);
    return 0;
}
