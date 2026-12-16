/* runrss: runs ARGV, writes "SECONDS MAXRSS_BYTES STATUS" to stderr. A small launcher, so the
 * child's peak RSS is its own: a child forked from the Python harness would count Python's pages
 * (Linux keeps the pre-exec maximum in ru_maxrss). Part of tools/bench/std (measurement only). */
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    struct timespec a, b;
    clock_gettime(CLOCK_MONOTONIC, &a);
    pid_t pid = fork();
    if (pid == 0) { execvp(argv[1], argv + 1); _exit(127); }
    int st; struct rusage ru;
    if (wait4(pid, &st, 0, &ru) < 0) return 2;
    clock_gettime(CLOCK_MONOTONIC, &b);
    double dt = (double)(b.tv_sec - a.tv_sec) + (double)(b.tv_nsec - a.tv_nsec) / 1e9;
#ifdef __APPLE__
    long long rss = (long long)ru.ru_maxrss;
#else
    long long rss = (long long)ru.ru_maxrss * 1024;
#endif
    int code = WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
    fprintf(stderr, "%.6f %lld %d\n", dt, rss, code);
    return 0;
}
