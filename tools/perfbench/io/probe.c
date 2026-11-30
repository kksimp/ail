/* Where does file I/O time go? Variants of the same reads and writes in C (ail#1663). Used by probe-mac.sh.
 *   probe MODE FILE [OUT]   prints "MODE ms".
 * Reads of CH bytes (env CH, default 4 MiB): rd_reuse (one buffer), rd_malloc (malloc and free each),
 * rd_mmap (fresh mmap, munmap each), rd_keep (fresh mmap, never unmapped), rd_open (reopen per chunk).
 * Writes of the whole file: wr_one (one write), wr_chunks (CH-byte writes, one descriptor),
 * wr_reopen (open, write CH, close per chunk), wr_unlink (one write to a file removed first). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/mman.h>
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
int main(int c, char **v) {
    const char *m = v[1], *p = v[2];
    size_t ch = getenv("CH") ? (size_t)atol(getenv("CH")) : (4u << 20);
    double t0 = now();
    size_t n = 0;
    if (!strncmp(m, "rd_", 3)) {
        int fd = open(p, O_RDONLY);
        char *b = malloc(ch);
        off_t off = 0;
        for (;;) {
            if (!strcmp(m, "rd_malloc")) b = malloc(ch);
            if (!strcmp(m, "rd_mmap") || !strcmp(m, "rd_keep")) b = mmap(0, ch, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
            if (!strcmp(m, "rd_open")) fd = open(p, O_RDONLY);
            ssize_t r = pread(fd, b, ch, off);
            if (!strcmp(m, "rd_open")) close(fd);
            if (!strcmp(m, "rd_malloc")) free(b);
            if (!strcmp(m, "rd_mmap")) munmap(b, ch);
            if (r <= 0) break;
            n += r; off += r;
        }
        printf("%s %.0f\n", m, (now() - t0) * 1e3);
        return 0;
    }
    int fd = open(p, O_RDONLY);
    struct stat st; fstat(fd, &st);
    size_t sz = st.st_size;
    char *b = malloc(sz);
    while (n < sz) { ssize_t r = read(fd, b + n, sz - n); if (r <= 0) break; n += r; }
    close(fd);
    const char *o = v[3];
    if (!strcmp(m, "wr_unlink")) unlink(o);
    t0 = now();
    if (!strcmp(m, "wr_one") || !strcmp(m, "wr_unlink")) {
        int w = open(o, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        size_t d = 0; while (d < sz) { ssize_t r = write(w, b + d, sz - d); if (r <= 0) break; d += r; }
        close(w);
    } else if (!strcmp(m, "wr_chunks")) {
        int w = open(o, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        for (size_t d = 0; d < sz; d += ch) write(w, b + d, d + ch < sz ? ch : sz - d);
        close(w);
    } else if (!strcmp(m, "wr_reopen")) {
        int w = open(o, O_WRONLY | O_CREAT | O_TRUNC, 0644); close(w);
        for (size_t d = 0; d < sz; d += ch) {
            w = open(o, O_WRONLY | O_CREAT, 0644); lseek(w, d, SEEK_SET);
            write(w, b + d, d + ch < sz ? ch : sz - d); close(w);
        }
    }
    printf("%s %.0f\n", m, (now() - t0) * 1e3);
    return 0;
}
