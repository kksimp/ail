#include "hmap.h"
#include "yyjson.h"
#include <stdio.h>

typedef struct { long objects, arrays, strings, numbers, other, text_bytes; double sum; } stats;

static void walk(yyjson_val *v, stats *s) {
    if (yyjson_is_obj(v)) {
        s->objects++;
        yyjson_obj_iter it = yyjson_obj_iter_with(v); yyjson_val *k;
        while ((k = yyjson_obj_iter_next(&it))) walk(yyjson_obj_iter_get_val(k), s);
    } else if (yyjson_is_arr(v)) {
        s->arrays++;
        yyjson_arr_iter it = yyjson_arr_iter_with(v); yyjson_val *x;
        while ((x = yyjson_arr_iter_next(&it))) walk(x, s);
    } else if (yyjson_is_str(v)) { s->strings++; s->text_bytes += (long)yyjson_get_len(v); }
    else if (yyjson_is_num(v)) { s->numbers++; s->sum += yyjson_get_num(v); }
    else s->other++;
}

int main(int argc, char **argv) {
    size_t n;
    char *text = read_file(argv[argc - 1], &n);
    yyjson_doc *doc = yyjson_read(text, n, 0);
    if (!doc) return 1;
    stats s = {0};
    walk(yyjson_doc_get_root(doc), &s);
    size_t len;
    char *out = yyjson_write(doc, 0, &len);
    printf("objects %ld, arrays %ld, strings %ld (%ld bytes), numbers %ld, other %ld\n",
           s.objects, s.arrays, s.strings, s.text_bytes, s.numbers, s.other);
    printf("sum %.2f, written %zu\n", s.sum, len);
    free(out);
    return 0;
}
