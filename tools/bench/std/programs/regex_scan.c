#define PCRE2_CODE_UNIT_WIDTH 8
#include <pcre2.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv) {
    long n = argc > 1 ? atol(argv[1]) : 100000, seed = 11;
    const char *w[] = {"alpha7", "beta42", "gamma", "delta1234", "eps", "zeta99", "eta12345", "theta", "iota3", "kappa808"};
    size_t cap = 1024, len = 0;
    char *text = malloc(cap);
    for (long i = 0; i < n; i++) {
        seed = (seed * 3877 + 29573) % 139968;
        const char *s = w[seed % 10]; size_t k = strlen(s);
        while (len + k + 2 > cap) { cap *= 2; text = realloc(text, cap); }
        if (i) text[len++] = ' ';
        memcpy(text + len, s, k); len += k;
    }
    int err; PCRE2_SIZE eoff;
    pcre2_code *tok = pcre2_compile((PCRE2_SPTR)"[a-z]+[0-9]{2,4}", PCRE2_ZERO_TERMINATED, 0, &err, &eoff, NULL);
    pcre2_jit_compile(tok, PCRE2_JIT_COMPLETE);
    pcre2_match_data *md = pcre2_match_data_create_from_pattern(tok, NULL);
    long count = 0, total = 0; PCRE2_SIZE at = 0;
    while (pcre2_jit_match(tok, (PCRE2_SPTR)text, len, at, 0, md, NULL) > 0) {
        PCRE2_SIZE *ov = pcre2_get_ovector_pointer(md);
        count++; total += (long)(ov[1] - ov[0]); at = ov[1];
    }
    pcre2_code *vow = pcre2_compile((PCRE2_SPTR)"[aeiou]", PCRE2_ZERO_TERMINATED, 0, &err, &eoff, NULL);
    pcre2_jit_compile(vow, PCRE2_JIT_COMPLETE);
    PCRE2_SIZE olen = len + 1;
    char *out = malloc(olen);
    pcre2_substitute(vow, (PCRE2_SPTR)text, len, 0, PCRE2_SUBSTITUTE_GLOBAL, NULL, NULL,
                     (PCRE2_SPTR)"_", 1, (PCRE2_UCHAR *)out, &olen);
    printf("tokens %ld, token bytes %ld, replaced %zu %.30s\n", count, total, (size_t)olen, out);
    return 0;
}
