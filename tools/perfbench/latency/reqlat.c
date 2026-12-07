/* Twin of reqlat.ail: malloc/free, one request timed at a time. */
#define _POSIX_C_SOURCE 199309L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct { char *name; char *tags[4]; long *vals; } Session;

static long now_ns(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long)t.tv_sec * 1000000000L + t.tv_nsec;
}

static char *fmt(const char *f, long a, long b) {
    char buf[64];
    int n = snprintf(buf, sizeof buf, f, a, b);
    char *s = malloc(n + 1);
    memcpy(s, buf, n + 1);
    return s;
}

static Session *make(long id, long i) {
    Session *s = malloc(sizeof *s);
    for (int j = 0; j < 4; j++) s->tags[j] = fmt("t%ld-%ld", j, id);
    s->vals = malloc(16 * sizeof(long));
    for (int j = 0; j < 16; j++) s->vals[j] = id * 16 + j + i;
    s->name = fmt("user-%ld-%ld", id, i);
    return s;
}

static void drop(Session *s) {
    free(s->name);
    for (int j = 0; j < 4; j++) free(s->tags[j]);
    free(s->vals);
    free(s);
}

static long weigh(Session *s) {
    long t = strlen(s->name);
    for (int j = 0; j < 4; j++) t += strlen(s->tags[j]);
    for (int j = 0; j < 16; j++) t += s->vals[j];
    return t;
}

static int cmp(const void *a, const void *b) {
    long x = *(const long *)a, y = *(const long *)b;
    return (x > y) - (x < y);
}

static long pct(long *v, long n, long p) { return v[(n - 1) * p / 1000]; }

int main(int argc, char **argv) {
    long n = argc > 1 ? atol(argv[1]) : 2000000;
    long k = argc > 2 ? atol(argv[2]) : 200000;
    Session **sessions = malloc(k * sizeof *sessions);
    for (long id = 0; id < k; id++) sessions[id] = make(id, 0);
    long *lat = calloc(n, sizeof(long));
    long x = 12345, sum = 0;
    for (long i = 0; i < n; i++) {
        long t0 = now_ns();
        x = (x * 1103515245 + 12345) % 2147483648L;
        long id = x % k;
        Session *s = make(id, i);
        sum += weigh(s);
        drop(sessions[id]);
        sessions[id] = s;
        lat[i] = now_ns() - t0;
    }
    qsort(lat, n, sizeof(long), cmp);
    printf("checksum %ld\n", sum);
    fprintf(stderr, "lat_ns p50 %ld p99 %ld p999 %ld max %ld\n", pct(lat, n, 500), pct(lat, n, 990), pct(lat, n, 999), lat[n - 1]);
    return 0;
}
