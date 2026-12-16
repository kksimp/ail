#define PCRE2_CODE_UNIT_WIDTH 8
#include "hmap.h"
#include <pcre2.h>
#include <stdio.h>

int main(int argc, char **argv) {
    size_t n;
    char *text = read_file(argv[argc - 1], &n);
    int err; PCRE2_SIZE eoff;
    pcre2_code *re = pcre2_compile((PCRE2_SPTR)"([a-z]+)([0-9]+)@([a-z]+)\\.(com|org)", PCRE2_ZERO_TERMINATED, 0, &err, &eoff, NULL);
    pcre2_jit_compile(re, PCRE2_JIT_COMPLETE);
    pcre2_match_data *md = pcre2_match_data_create_from_pattern(re, NULL);
    long count = 0, users = 0, orgs = 0, num = 0;
    PCRE2_SIZE at = 0;
    while (pcre2_jit_match(re, (PCRE2_SPTR)text, n, at, 0, md, NULL) > 0) {
        PCRE2_SIZE *ov = pcre2_get_ovector_pointer(md);
        count++;
        users += (long)(ov[3] - ov[2]);
        num += strtol(text + ov[4], NULL, 10);
        if (ov[9] - ov[8] == 3 && memcmp(text + ov[8], "org", 3) == 0) orgs++;
        at = ov[1];
    }
    printf("matches %ld, user bytes %ld, numbers %ld, org %ld\n", count, users, num, orgs);
    return 0;
}
