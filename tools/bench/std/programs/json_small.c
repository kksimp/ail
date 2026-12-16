#include "hmap.h"
#include "yyjson.h"
#include <stdio.h>

int main(int argc, char **argv) {
    size_t len;
    char *p = read_file(argv[argc - 1], &len), *end = p + len;
    long n = 0, books = 0, ids = 0;
    double value = 0;
    while (p < end) {
        char *e = memchr(p, '\n', (size_t)(end - p));
        if (!e) e = end;
        yyjson_doc *d = yyjson_read(p, (size_t)(e - p), 0);
        yyjson_val *r = yyjson_doc_get_root(d);
        n++;
        ids += yyjson_get_sint(yyjson_obj_get(r, "id"));
        const char *k = yyjson_get_str(yyjson_obj_get(r, "kind"));
        if (k && strcmp(k, "book") == 0) books++;
        value += yyjson_get_num(yyjson_obj_get(r, "price")) * yyjson_get_num(yyjson_obj_get(r, "qty"));
        yyjson_doc_free(d);
        p = e + 1;
    }
    printf("records %ld, books %ld, ids %ld, value %.2f\n", n, books, ids, value);
    return 0;
}
