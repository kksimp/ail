#include "hmap.h"
#include <stdio.h>

int main(int argc, char **argv) {
    size_t n;
    unsigned char *s = (unsigned char *)read_file(argv[argc - 1], &n);
    long chars = 0, wide = 0, spaces = 0, sum = 0;
    for (size_t i = 0; i < n;) {
        unsigned c = s[i];
        long code;
        if (c < 0x80) { code = c; i += 1; }
        else if (c < 0xE0) { code = ((c & 0x1F) << 6) | (s[i + 1] & 0x3F); i += 2; }
        else if (c < 0xF0) { code = ((c & 0x0F) << 12) | ((s[i + 1] & 0x3F) << 6) | (s[i + 2] & 0x3F); i += 3; }
        else { code = ((long)(c & 0x07) << 18) | ((s[i + 1] & 0x3F) << 12) | ((s[i + 2] & 0x3F) << 6) | (s[i + 3] & 0x3F); i += 4; }
        chars++;
        if (code > 127) wide++;
        if (code == ' ') spaces++;
        sum = (sum + code * (chars % 7 + 1)) % 1000000007;
    }
    printf("bytes %zu, chars %ld, non-ascii %ld, spaces %ld, check %ld\n", n, chars, wide, spaces, sum);
    return 0;
}
