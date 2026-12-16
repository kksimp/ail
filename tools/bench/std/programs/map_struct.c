#include "hmap.h"
#include <stdio.h>

typedef struct { long balance, deposits, last; } account;

int main(int argc, char **argv) {
    long n = argc > 1 ? atol(argv[1]) : 3000000, seed = 3;
    imap idx; imap_init(&idx, 16);
    size_t cap = 1024, len = 0;
    account *as = malloc(cap * sizeof(account));
    for (long i = 0; i < n; i++) {
        seed = (seed * 1103515245 + 12345) % 2147483648L;
        long id = (seed >> 4) % 100000, amount = seed % 1000 - 400;
        int64_t *slot = imap_put(&idx, id, -1);
        if (*slot < 0) {
            if (len == cap) { cap *= 2; as = realloc(as, cap * sizeof(account)); }
            as[len] = (account){0, 0, 0}; *slot = (int64_t)len++;
        }
        account *a = &as[*slot];
        a->balance += amount;
        if (amount > 0) a->deposits++;
        a->last = i;
    }
    long balance = 0, deposits = 0, last = 0;
    for (size_t i = 0; i < len; i++) { balance += as[i].balance; deposits += as[i].deposits; if (as[i].last > last) last = as[i].last; }
    printf("accounts %zu, balance %ld, deposits %ld, last %ld\n", len, balance, deposits, last);
    return 0;
}
