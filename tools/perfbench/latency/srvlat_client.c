/* Load generator for srvlat (the AIL server srvlat.ail and its C twin
   srvlat.c): CONNS threads, each with one TCP connection to 127.0.0.1:PORT,
   send REQUESTS / CONNS requests one at a time (an 8-byte little-endian id,
   answered by an 8-byte weight) and time each round trip. Then each sends -1
   to end its connection. Prints `checksum S` (the sum of every weight) on
   standard output, `lat_ns p50 A p99 B p999 C max D` and `slow_5ms N` (the
   requests that took over 5 ms) on standard error.
   Usage: srvlat_client PORT [REQUESTS] [CONNS] */
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE /* INADDR_LOOPBACK on macOS */
#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static int port;
static long per;
static long *lat;
static long sums[256];

static long now_ns(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long)t.tv_sec * 1000000000L + t.tv_nsec;
}

static void full(int fd, char *b, long n, int out) {
    long d = 0;
    while (d < n) {
        long r = out ? write(fd, b + d, n - d) : read(fd, b + d, n - d);
        if (r <= 0) { perror("srvlat_client"); exit(1); }
        d += r;
    }
}

static void *run(void *arg) {
    long t = (long)arg;
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(fd, (struct sockaddr *)&a, sizeof a) != 0) { perror("connect"); exit(1); }
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
    long x = 12345 + t, sum = 0;
    for (long i = 0; i < per; i++) {
        x = (x * 1103515245 + 12345) % 2147483648L;
        int64_t id = x, w;
        long t0 = now_ns();
        full(fd, (char *)&id, 8, 1);
        full(fd, (char *)&w, 8, 0);
        lat[t * per + i] = now_ns() - t0;
        sum += w;
    }
    int64_t end = -1;
    full(fd, (char *)&end, 8, 1);
    close(fd);
    sums[t] = sum;
    return NULL;
}

static int cmp(const void *a, const void *b) {
    long x = *(const long *)a, y = *(const long *)b;
    return (x > y) - (x < y);
}

static long pct(long *v, long n, long p) { return v[(n - 1) * p / 1000]; }

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: srvlat_client PORT [REQUESTS] [CONNS]\n"); return 2; }
    port = atoi(argv[1]);
    long n = argc > 2 ? atol(argv[2]) : 1000000;
    long conns = argc > 3 ? atol(argv[3]) : 1;
    if (conns < 1 || conns > 256) conns = 1;
    per = n / conns;
    n = per * conns;
    lat = calloc(n, sizeof(long));
    pthread_t th[256];
    for (long t = 0; t < conns; t++) pthread_create(&th[t], NULL, run, (void *)t);
    long sum = 0;
    for (long t = 0; t < conns; t++) { pthread_join(th[t], NULL); sum += sums[t]; }
    qsort(lat, n, sizeof(long), cmp);
    printf("checksum %ld\n", sum);
    long slow = 0;
    for (long i = 0; i < n; i++) slow += lat[i] > 5000000L;
    fprintf(stderr, "slow_5ms %ld\n", slow);
    fprintf(stderr, "lat_ns p50 %ld p99 %ld p999 %ld max %ld\n", pct(lat, n, 500), pct(lat, n, 990), pct(lat, n, 999), lat[n - 1]);
    return 0;
}
