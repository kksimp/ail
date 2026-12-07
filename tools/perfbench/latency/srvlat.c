/* Twin of srvlat.ail: the same server with malloc/free and one thread per
   connection. Usage: srvlat [SESSIONS] [CONNS]. */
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
#include <unistd.h>

typedef struct { char *name; char *tags[4]; long *vals; } Session;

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

typedef struct { int fd; long k; long sum; } Conn;

static int full(int fd, char *b, long n, int out) {
    long d = 0;
    while (d < n) {
        long r = out ? write(fd, b + d, n - d) : read(fd, b + d, n - d);
        if (r <= 0) return 0;
        d += r;
    }
    return 1;
}

static void *serve(void *arg) {
    Conn *c = arg;
    Session **sessions = malloc(c->k * sizeof *sessions);
    for (long id = 0; id < c->k; id++) sessions[id] = make(id, 0);
    long i = 0;
    int64_t id;
    while (full(c->fd, (char *)&id, 8, 0) && id >= 0) {
        Session *s = make(id % c->k, i);
        int64_t w = weigh(s);
        drop(sessions[id % c->k]);
        sessions[id % c->k] = s;
        c->sum += w;
        i++;
        if (!full(c->fd, (char *)&w, 8, 1)) break;
    }
    close(c->fd);
    for (long j = 0; j < c->k; j++) drop(sessions[j]);
    free(sessions);
    return NULL;
}

int main(int argc, char **argv) {
    long k = argc > 1 ? atol(argv[1]) : 200000;
    long conns = argc > 2 ? atol(argv[2]) : 1;
    if (conns < 1 || conns > 256) conns = 1;
    int l = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t al = sizeof a;
    if (bind(l, (struct sockaddr *)&a, sizeof a) != 0 || listen(l, 64) != 0) { perror("listen"); return 1; }
    getsockname(l, (struct sockaddr *)&a, &al);
    fprintf(stderr, "port %d\n", ntohs(a.sin_port));
    Conn cs[256];
    pthread_t th[256];
    for (long t = 0; t < conns; t++) {
        cs[t].fd = accept(l, NULL, NULL);
        cs[t].k = k / conns;
        cs[t].sum = 0;
        pthread_create(&th[t], NULL, serve, &cs[t]);
    }
    long sum = 0;
    for (long t = 0; t < conns; t++) { pthread_join(th[t], NULL); sum += cs[t].sum; }
    printf("checksum %ld\n", sum);
    return 0;
}
