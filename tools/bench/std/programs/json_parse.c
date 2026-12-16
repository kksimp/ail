#include "yyjson.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void totals(yyjson_val *arr, long *ids, long *oks) {
    *ids = 0; *oks = 0;
    yyjson_arr_iter it = yyjson_arr_iter_with(arr); yyjson_val *x;
    while ((x = yyjson_arr_iter_next(&it))) {
        *ids += yyjson_get_sint(yyjson_obj_get(x, "id"));
        if (yyjson_get_bool(yyjson_obj_get(x, "ok"))) (*oks)++;
    }
}

int main(int argc, char **argv) {
    long n = argc > 1 ? atol(argv[1]) : 50000;
    size_t cap = 1024, len = 0;
    char *text = malloc(cap);
    text[len++] = '[';
    for (long i = 0; i < n; i++) {
        char tmp[128];
        int k = snprintf(tmp, sizeof tmp, "%s{\"id\":%ld,\"name\":\"item-%ld\",\"tags\":[\"a\",\"b%ld\"],\"ok\":%s}",
                         i ? "," : "", i, i, i % 7, i % 3 == 0 ? "true" : "false");
        while (len + (size_t)k + 2 > cap) { cap *= 2; text = realloc(text, cap); }
        memcpy(text + len, tmp, (size_t)k); len += (size_t)k;
    }
    text[len++] = ']';
    yyjson_doc *doc = yyjson_read(text, len, 0);
    long ids, oks, ids2, oks2;
    totals(yyjson_doc_get_root(doc), &ids, &oks);
    size_t olen;
    char *out = yyjson_write(doc, 0, &olen);
    yyjson_doc *again = yyjson_read(out, olen, 0);
    totals(yyjson_doc_get_root(again), &ids2, &oks2);
    printf("records %ld, id sum %ld, ok %ld, round trip %s\n", n, ids, oks, ids == ids2 && oks == oks2 ? "true" : "false");
    return 0;
}
