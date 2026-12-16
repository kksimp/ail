#define PCRE2_CODE_UNIT_WIDTH 8
#include "hmap.h"
#include <pcre2.h>
#include <stdio.h>

int main(int argc, char **argv) {
    size_t n;
    char *text = read_file(argv[argc - 1], &n);
    int err; PCRE2_SIZE eoff;
    pcre2_code *re = pcre2_compile((PCRE2_SPTR)"apple|banana|cherry", PCRE2_ZERO_TERMINATED, 0, &err, &eoff, NULL);
    pcre2_jit_compile(re, PCRE2_JIT_COMPLETE);
    pcre2_match_data *md = pcre2_match_data_create_from_pattern(re, NULL);
    long count = 0, total = 0;
    PCRE2_SIZE at = 0;
    while (pcre2_jit_match(re, (PCRE2_SPTR)text, n, at, 0, md, NULL) > 0) {
        PCRE2_SIZE *ov = pcre2_get_ovector_pointer(md);
        count++; total += (long)(ov[1] - ov[0]);
        at = ov[1] > ov[0] ? ov[1] : ov[1] + 1;
    }
    printf("matches %ld, length %ld\n", count, total);
    return 0;
}
