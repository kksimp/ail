// The std.audio host for Linux (spec std.audio.9-10, ADR 0949): plays and
// records through ALSA (libasound). One text line in, one line out, the same
// protocol as the macOS host: `play RATE CH BASE64` -> `done`,
// `rec MS RATE CH` -> `data RATE CH BASE64`, anything wrong -> `error TEXT`.
// Streaming output (std.audio.12): `open_stream RATE CH` -> `ok`, `write BASE64`,
// `clock`, `pause`, `resume`, `flush` -> `played N buffered M`, `close_stream` -> `ok`.
// `writef BASE64` queues 32-bit float samples (std.audio.13); the status adds
// `routes 0` (std.audio.14: ALSA's "default" follows the user's output itself)
// and `delay D`, the output's own delay in frames (std.audio.41).
// Streaming input (std.audio.15): `open_input RATE CH` -> `input RATE CH BT NAME`,
// `read` -> `dataf RATE CH [BASE64]` (32-bit floats), `close_input` -> `ok`.
// Audio is little-endian 16-bit PCM, interleaved. The device is "default",
// or $AIL_ALSA_DEVICE (for example "null" on a machine with no sound card).
// A device that goes away under a stream is opened anew when it, or another
// default, comes (std.audio.14); until then `write` answers `error no device`.
// With $AIL_AUDIO_FAKE=1 streaming uses a pretend device that the requests
// `unplug` and `plug` take away and bring back, for a test with no sound card.
// `--null` (or $AIL_AUDIO_NULL=1) makes streaming use a silent device whose
// clock runs in real time, so a test needs no sound card.
#include <alsa/asoundlib.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static const char *dev_name(void) {
    const char *d = getenv("AIL_ALSA_DEVICE");
    return d && *d ? d : "default";
}

static void fail(const char *what, int e) {
    printf("error %s: %s\n", what, snd_strerror(e));
    fflush(stdout);
}

static int b64val(int c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+' || c == '-') return 62;
    if (c == '/' || c == '_') return 63;
    return -1;
}

// Decodes base64 text; returns the byte count, or -1 on bad input.
static long b64decode(const char *s, uint8_t *out) {
    long n = 0;
    uint32_t acc = 0;
    int bits = 0;
    for (; *s && *s != '=' && *s != '\n' && *s != '\r'; s++) {
        int v = b64val((unsigned char)*s);
        if (v < 0) return -1;
        acc = (acc << 6) | (uint32_t)v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out[n++] = (uint8_t)(acc >> bits);
        }
    }
    return n;
}

static void b64write(const uint8_t *p, size_t n) {
    static const char t[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    char buf[4096];
    size_t k = 0;
    for (size_t i = 0; i < n; i += 3) {
        uint32_t v = (uint32_t)p[i] << 16;
        if (i + 1 < n) v |= (uint32_t)p[i + 1] << 8;
        if (i + 2 < n) v |= p[i + 2];
        buf[k++] = t[v >> 18 & 63];
        buf[k++] = t[v >> 12 & 63];
        buf[k++] = i + 1 < n ? t[v >> 6 & 63] : '=';
        buf[k++] = i + 2 < n ? t[v & 63] : '=';
        if (k >= sizeof buf - 4) { fwrite(buf, 1, k, stdout); k = 0; }
    }
    fwrite(buf, 1, k, stdout);
}

// Opens the device with 16-bit interleaved samples; `*rate` and `*ch` are
// what was asked for and become what the device gave.
static snd_pcm_t *open_pcm_fmt(snd_pcm_stream_t dir, snd_pcm_format_t fmt, unsigned *rate, unsigned *ch, int *err_out) {
    snd_pcm_t *pcm = NULL;
    snd_pcm_hw_params_t *hw;
    int e = snd_pcm_open(&pcm, dev_name(), dir, 0);
    if (e < 0) { *err_out = e; return NULL; }
    snd_pcm_hw_params_alloca(&hw);
    snd_pcm_hw_params_any(pcm, hw);
    if ((e = snd_pcm_hw_params_set_access(pcm, hw, SND_PCM_ACCESS_RW_INTERLEAVED)) < 0 ||
        (e = snd_pcm_hw_params_set_format(pcm, hw, fmt)) < 0 ||
        (e = snd_pcm_hw_params_set_rate_resample(pcm, hw, 1)) < 0 ||
        (e = snd_pcm_hw_params_set_channels_near(pcm, hw, ch)) < 0 ||
        (e = snd_pcm_hw_params_set_rate_near(pcm, hw, rate, NULL)) < 0) {
        snd_pcm_close(pcm);
        *err_out = e;
        return NULL;
    }
    unsigned lat = 100000;  // 100 ms buffer
    snd_pcm_hw_params_set_buffer_time_near(pcm, hw, &lat, NULL);
    if ((e = snd_pcm_hw_params(pcm, hw)) < 0) {
        snd_pcm_close(pcm);
        *err_out = e;
        return NULL;
    }
    return pcm;
}

static snd_pcm_t *open_pcm(snd_pcm_stream_t dir, unsigned *rate, unsigned *ch, int *err_out) {
    return open_pcm_fmt(dir, SND_PCM_FORMAT_S16_LE, rate, ch, err_out);
}

// Writes `frames` frames of `ch`-channel audio; if the device has a different
// channel count, the clip is mixed to it (mono is repeated, extras dropped).
static void play(unsigned rate, unsigned ch, const uint8_t *data, long bytes) {
    long frames = bytes / (2 * (long)ch);
    if (frames <= 0) { puts("done"); fflush(stdout); return; }
    unsigned dr = rate, dc = ch;
    int e = 0;
    snd_pcm_t *pcm = open_pcm(SND_PCM_STREAM_PLAYBACK, &dr, &dc, &e);
    if (!pcm) { fail("open", e); return; }
    const int16_t *src = (const int16_t *)data;
    int16_t *mixed = NULL;
    if (dc != ch) {
        mixed = malloc((size_t)frames * dc * 2);
        if (!mixed) { snd_pcm_close(pcm); puts("error out of memory"); fflush(stdout); return; }
        for (long i = 0; i < frames; i++)
            for (unsigned c = 0; c < dc; c++)
                mixed[i * dc + c] = src[i * ch + (c < ch ? c : ch - 1)];
        src = mixed;
    }
    long done = 0;
    while (done < frames) {
        snd_pcm_sframes_t n = snd_pcm_writei(pcm, src + done * dc, (snd_pcm_uframes_t)(frames - done));
        if (n < 0) {
            n = snd_pcm_recover(pcm, (int)n, 1);
            if (n < 0) { fail("write", (int)n); free(mixed); snd_pcm_close(pcm); return; }
            continue;
        }
        done += n;
    }
    snd_pcm_drain(pcm);
    snd_pcm_close(pcm);
    free(mixed);
    puts("done");
    fflush(stdout);
}

static void record(long ms, unsigned rate, unsigned ch) {
    int e = 0;
    snd_pcm_t *pcm = open_pcm(SND_PCM_STREAM_CAPTURE, &rate, &ch, &e);
    if (!pcm) { fail("open", e); return; }
    long frames = (long)((double)rate * (double)ms / 1000.0);
    int16_t *buf = malloc((size_t)(frames > 0 ? frames : 1) * ch * 2);
    if (!buf) { snd_pcm_close(pcm); puts("error out of memory"); fflush(stdout); return; }
    long got = 0;
    snd_pcm_prepare(pcm);
    while (got < frames) {
        snd_pcm_sframes_t n = snd_pcm_readi(pcm, buf + got * ch, (snd_pcm_uframes_t)(frames - got));
        if (n < 0) {
            n = snd_pcm_recover(pcm, (int)n, 1);
            if (n < 0) { fail("read", (int)n); free(buf); snd_pcm_close(pcm); return; }
            continue;
        }
        got += n;
    }
    snd_pcm_close(pcm);
    printf("data %u %u ", rate, ch);
    b64write((const uint8_t *)buf, (size_t)got * ch * 2);
    putchar('\n');
    fflush(stdout);
    free(buf);
}

// ---- Streaming output (std.audio.12) ----
// A writer thread feeds ALSA from a queue of chunks. `played` is the frames the
// device has finished: frames handed to ALSA minus ALSA's own delay. With
// `--null` no device is opened and the clock is simulated in real time.
typedef struct chunk { struct chunk *next; int16_t *d; long frames; long off; } chunk;
static struct {
    pthread_mutex_t mu;
    pthread_cond_t cv;
    int open, null, paused, quit;
    int gone;      // the device went away and none has come yet
    int routes;    // times it was opened anew
    snd_pcm_t *pcm;
    pthread_t th;
    unsigned rate, ch, dc;
    chunk *head, *tail;
    long total;    // frames accepted since the last flush
    long written;  // frames handed to ALSA since the last flush
    long delay;    // frames between leaving ALSA's buffer and being heard, last measured
    double nplayed;
    struct timespec last;
} S = { .mu = PTHREAD_MUTEX_INITIALIZER, .cv = PTHREAD_COND_INITIALIZER };

static int null_mode = 0;
// The pretend device of $AIL_AUDIO_FAKE=1, and whether it is there.
static int fake_mode = 0, fake_plugged = 1;

static void free_queue(void) {
    while (S.head) { chunk *c = S.head; S.head = c->next; free(c->d); free(c); }
    S.tail = NULL;
}

// The device went away: drop what was queued and zero the clock, as a flush
// does. Caller holds S.mu.
static void lose(void) {
    if (S.pcm) { snd_pcm_close(S.pcm); S.pcm = NULL; }
    free_queue();
    S.total = S.written = S.delay = 0;
    S.gone = 1;
}

// Opens the device again if one is there now. Caller holds S.mu.
static void back(void) {
    if (!S.gone) return;
    if (fake_mode) {
        if (!fake_plugged) return;
    } else {
        unsigned dr = S.rate, dc = S.ch;
        int e = 0;
        S.pcm = open_pcm(SND_PCM_STREAM_PLAYBACK, &dr, &dc, &e);
        if (!S.pcm) return;
        S.dc = dc;
    }
    S.gone = 0;
    S.routes++;
}

// Loses a device that says it is disconnected, and takes one that came. Caller holds S.mu.
static void look(void) {
    if (!S.null && !S.gone && !fake_mode && snd_pcm_state(S.pcm) == SND_PCM_STATE_DISCONNECTED) lose();
    back();
}

static void *writer(void *arg) {
    (void)arg;
    pthread_mutex_lock(&S.mu);
    while (!S.quit) {
        if (S.gone) {
            pthread_mutex_unlock(&S.mu);
            usleep(200000);
            pthread_mutex_lock(&S.mu);
            if (!S.quit) back();
            continue;
        }
        if (!S.head || S.paused) { pthread_cond_wait(&S.cv, &S.mu); continue; }
        snd_pcm_sframes_t av = fake_mode ? (snd_pcm_sframes_t)S.rate : snd_pcm_avail_update(S.pcm);
        if (av < 0) {
            if (snd_pcm_recover(S.pcm, (int)av, 1) < 0) { lose(); continue; }
            av = 0;
        }
        if (av == 0) {
            pthread_mutex_unlock(&S.mu);
            usleep(5000);
            pthread_mutex_lock(&S.mu);
            continue;
        }
        chunk *c = S.head;
        long n = c->frames - c->off;
        if (n > av) n = av;
        snd_pcm_sframes_t w = fake_mode ? n : snd_pcm_writei(S.pcm, c->d + c->off * S.dc, (snd_pcm_uframes_t)n);
        if (w < 0) {
            if (snd_pcm_recover(S.pcm, (int)w, 1) < 0) lose();
            continue;
        }
        c->off += w;
        S.written += w;
        if (c->off >= c->frames) {
            S.head = c->next;
            if (!S.head) S.tail = NULL;
            free(c->d);
            free(c);
        }
    }
    pthread_mutex_unlock(&S.mu);
    return NULL;
}

// Advances the silent clock to now. Caller holds S.mu.
static void null_tick(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    if (!S.paused) {
        double el = (double)(now.tv_sec - S.last.tv_sec) + (double)(now.tv_nsec - S.last.tv_nsec) / 1e9;
        S.nplayed += el * (double)S.rate;
    }
    S.last = now;
    if (S.nplayed > (double)S.total) S.nplayed = (double)S.total;
}

// Caller holds S.mu.
static void print_status(void) {
    long played;
    if (!S.null) look();
    if (S.null) {
        null_tick();
        played = (long)S.nplayed;
    } else if (fake_mode || S.gone) {
        played = S.gone ? 0 : S.written;
    } else {
        snd_pcm_sframes_t d = 0;
        snd_pcm_state_t st = snd_pcm_state(S.pcm);
        if (st == SND_PCM_STATE_PREPARED) d = S.written;
        else if (st != SND_PCM_STATE_RUNNING && st != SND_PCM_STATE_PAUSED) d = 0;
        else if (snd_pcm_delay(S.pcm, &d) < 0 || d < 0) d = 0;
        else {
            // ALSA's delay counts its buffer too: what is over is the output's own (std.audio.41).
            snd_pcm_uframes_t size = 0, period = 0;
            snd_pcm_sframes_t av = snd_pcm_avail_update(S.pcm);
            if (av >= 0 && snd_pcm_get_params(S.pcm, &size, &period) == 0) {
                long over = (long)d - ((long)size - (long)av);
                S.delay = over > 0 ? over : 0;
            }
        }
        played = S.written - (long)d;
        if (played < 0) played = 0;
        if (played > S.written) played = S.written;
    }
    printf("played %ld buffered %ld routes %d delay %ld\n", played, S.total - played, S.routes, S.delay);
    fflush(stdout);
}

static void stream_close(void) {
    if (!S.open) return;
    pthread_mutex_lock(&S.mu);
    S.quit = 1;
    pthread_cond_signal(&S.cv);
    pthread_mutex_unlock(&S.mu);
    if (!S.null) pthread_join(S.th, NULL);
    pthread_mutex_lock(&S.mu);
    free_queue();
    pthread_mutex_unlock(&S.mu);
    if (S.pcm) { snd_pcm_drop(S.pcm); snd_pcm_close(S.pcm); S.pcm = NULL; }
    S.open = 0;
    S.gone = 0;
}

static void stream_open(unsigned rate, unsigned ch) {
    stream_close();
    S.null = null_mode;
    S.paused = S.quit = S.gone = S.routes = 0;
    S.total = S.written = S.delay = 0;
    S.nplayed = 0;
    S.rate = rate;
    S.ch = ch;
    S.dc = ch;
    S.head = S.tail = NULL;
    clock_gettime(CLOCK_MONOTONIC, &S.last);
    if (!S.null) {
        if (fake_mode) {
            if (!fake_plugged) { puts("error no device"); fflush(stdout); return; }
        } else {
            unsigned dr = rate, dc = ch;
            int e = 0;
            S.pcm = open_pcm(SND_PCM_STREAM_PLAYBACK, &dr, &dc, &e);
            if (!S.pcm) { fail("open", e); return; }
            S.dc = dc;
        }
        if (pthread_create(&S.th, NULL, writer, NULL) != 0) {
            if (S.pcm) snd_pcm_close(S.pcm);
            S.pcm = NULL;
            puts("error cannot start the audio thread");
            fflush(stdout);
            return;
        }
    }
    S.open = 1;
    puts("ok");
    fflush(stdout);
}

// Queues `frames` frames of `S.ch`-channel samples, mixed to the device's channels.
static int enqueue(const int16_t *src, long frames) {
    pthread_mutex_lock(&S.mu);
    if (!S.null) look();
    if (S.gone) { pthread_mutex_unlock(&S.mu); puts("error no device"); fflush(stdout); return 0; }
    if (frames <= 0) { pthread_mutex_unlock(&S.mu); return 1; }
    int16_t *d = malloc((size_t)frames * S.dc * 2);
    chunk *c = malloc(sizeof *c);
    if (!d || !c) { pthread_mutex_unlock(&S.mu); free(d); free(c); puts("error out of memory"); fflush(stdout); return 0; }
    for (long i = 0; i < frames; i++)
        for (unsigned k = 0; k < S.dc; k++)
            d[i * S.dc + k] = src[i * S.ch + (k < S.ch ? k : S.ch - 1)];
    c->next = NULL; c->d = d; c->frames = frames; c->off = 0;
    if (S.tail) S.tail->next = c; else S.head = c;
    S.tail = c;
    S.total += frames;
    pthread_cond_signal(&S.cv);
    pthread_mutex_unlock(&S.mu);
    return 1;
}

// `write BASE64` (16-bit) or, with `f32`, `writef BASE64` (std.audio.13): the
// device here is opened 16-bit, so floats are rounded and clamped to it.
static int stream_write(const char *b64, int f32) {
    uint8_t *raw = malloc(strlen(b64) / 4 * 3 + 3);
    long n = raw ? b64decode(b64, raw) : -1;
    if (n < 0) { free(raw); puts("error bad audio data"); fflush(stdout); return 0; }
    int ok;
    if (!f32) {
        ok = enqueue((const int16_t *)raw, n / (2 * (long)S.ch));
    } else {
        long samples = n / 4;
        int16_t *s16 = malloc((size_t)(samples > 0 ? samples : 1) * 2);
        if (!s16) { free(raw); puts("error out of memory"); fflush(stdout); return 0; }
        for (long i = 0; i < samples; i++) {
            float v;
            memcpy(&v, raw + i * 4, 4);
            if (!(v == v)) v = 0;
            if (v > 1) v = 1;
            if (v < -1) v = -1;
            long q = (long)(v * 32767.0f + (v >= 0 ? 0.5f : -0.5f));
            s16[i] = (int16_t)q;
        }
        ok = enqueue(s16, samples / (long)S.ch);
        free(s16);
    }
    free(raw);
    return ok;
}

static void stream_cmd(const char *verb) {
    pthread_mutex_lock(&S.mu);
    if (S.null) null_tick();
    if (strcmp(verb, "pause") == 0) {
        if (!S.paused) {
            if (S.pcm) snd_pcm_pause(S.pcm, 1);  // ignored if the device cannot pause
            S.paused = 1;
        }
    } else if (strcmp(verb, "resume") == 0) {
        if (S.paused) {
            if (S.pcm) snd_pcm_pause(S.pcm, 0);
            S.paused = 0;
            pthread_cond_signal(&S.cv);
        }
    } else if (strcmp(verb, "flush") == 0) {
        free_queue();
        S.total = S.written = 0;
        S.nplayed = 0;
        if (S.pcm) { snd_pcm_drop(S.pcm); snd_pcm_prepare(S.pcm); }
    }
    print_status();
    pthread_mutex_unlock(&S.mu);
}

// ---- Streaming input (std.audio.15) ----
// A reader thread records 32-bit floats into a buffer that `read` empties.
// At most a minute is kept: older sound is dropped if nobody reads. With
// `--null` no device is opened and `read` gives silence at the real-time rate.
#define IN_MAX_SECONDS 60
static struct {
    pthread_mutex_t mu;
    int open, null, quit;
    snd_pcm_t *pcm;
    pthread_t th;
    unsigned rate, ch;
    float *buf;
    long frames, cap;
    struct timespec last;
} I = { .mu = PTHREAD_MUTEX_INITIALIZER };

static void *in_reader(void *arg) {
    (void)arg;
    float tmp[4096];
    long per = (long)(sizeof tmp / sizeof tmp[0]) / (long)I.ch;
    for (;;) {
        pthread_mutex_lock(&I.mu);
        int q = I.quit;
        pthread_mutex_unlock(&I.mu);
        if (q) break;
        // Never block in a read: with ALSA's pulse device (PulseAudio, PipeWire) nothing wakes a
        // blocked reader, and closing the input waited for it forever.
        int w = snd_pcm_wait(I.pcm, 100);
        if (w == 0) continue;
        snd_pcm_sframes_t n = w < 0 ? w : snd_pcm_avail_update(I.pcm);
        if (n == 0) { usleep(1000); continue; }
        if (n > 0) n = snd_pcm_readi(I.pcm, tmp, (snd_pcm_uframes_t)(n < per ? n : per));
        if (n < 0) {
            if (snd_pcm_recover(I.pcm, (int)n, 1) < 0) usleep(5000);
            continue;
        }
        pthread_mutex_lock(&I.mu);
        if (I.frames + n > I.cap) {  // full: drop the oldest
            long drop = I.frames + n - I.cap;
            if (drop > I.frames) drop = I.frames;
            memmove(I.buf, I.buf + drop * I.ch, (size_t)(I.frames - drop) * I.ch * sizeof(float));
            I.frames -= drop;
        }
        if (n > I.cap) n = I.cap;
        memcpy(I.buf + I.frames * I.ch, tmp, (size_t)n * I.ch * sizeof(float));
        I.frames += n;
        pthread_mutex_unlock(&I.mu);
    }
    return NULL;
}

static void input_close(void) {
    if (!I.open) return;
    pthread_mutex_lock(&I.mu);
    I.quit = 1;
    pthread_mutex_unlock(&I.mu);
    if (!I.null) pthread_join(I.th, NULL);
    if (I.pcm) snd_pcm_drop(I.pcm);
    if (I.pcm) { snd_pcm_close(I.pcm); I.pcm = NULL; }
    free(I.buf);
    I.buf = NULL;
    I.frames = 0;
    I.open = 0;
}

static int has_blue(const char *s) {
    for (; *s; s++)
        if (strncasecmp(s, "blue", 4) == 0) return 1;
    return 0;
}

static void input_open(unsigned rate, unsigned ch) {
    input_close();
    I.null = null_mode;
    I.quit = 0;
    I.frames = 0;
    const char *name = I.null ? "silent" : dev_name();
    char card[128] = "";
    if (!I.null) {
        int e = 0;
        I.pcm = open_pcm_fmt(SND_PCM_STREAM_CAPTURE, SND_PCM_FORMAT_FLOAT_LE, &rate, &ch, &e);
        if (!I.pcm) { fail("open input", e); return; }
        snd_pcm_info_t *info;
        snd_pcm_info_alloca(&info);
        if (snd_pcm_info(I.pcm, info) == 0) {
            snprintf(card, sizeof card, "%s", snd_pcm_info_get_name(info));
            if (card[0]) name = card;
        }
    }
    I.rate = rate;
    I.ch = ch;
    I.cap = (long)rate * IN_MAX_SECONDS;
    I.buf = malloc((size_t)I.cap * ch * sizeof(float));
    if (!I.buf) {
        if (I.pcm) { snd_pcm_close(I.pcm); I.pcm = NULL; }
        puts("error out of memory");
        return;
    }
    clock_gettime(CLOCK_MONOTONIC, &I.last);
    if (!I.null) {
        snd_pcm_prepare(I.pcm);
        snd_pcm_start(I.pcm);
        if (pthread_create(&I.th, NULL, in_reader, NULL) != 0) {
            snd_pcm_close(I.pcm);
            I.pcm = NULL;
            free(I.buf);
            I.buf = NULL;
            puts("error cannot start the input thread");
            return;
        }
    }
    I.open = 1;
    printf("input %u %u %d %s\n", rate, ch, has_blue(name), name);
}

static void input_read(void) {
    pthread_mutex_lock(&I.mu);
    if (I.null) {  // silence, as much as real time has passed
        struct timespec now;
        clock_gettime(CLOCK_MONOTONIC, &now);
        double el = (double)(now.tv_sec - I.last.tv_sec) + (double)(now.tv_nsec - I.last.tv_nsec) / 1e9;
        long n = (long)(el * (double)I.rate);
        if (n > I.cap) n = I.cap;
        if (n > 0) {
            memset(I.buf, 0, (size_t)n * I.ch * sizeof(float));
            I.frames = n;
            I.last = now;
        }
    }
    long n = I.frames;
    printf("dataf %u %u", I.rate, I.ch);
    if (n > 0) {
        putchar(' ');
        b64write((const uint8_t *)I.buf, (size_t)n * I.ch * sizeof(float));
    }
    putchar('\n');
    fflush(stdout);
    I.frames = 0;
    pthread_mutex_unlock(&I.mu);
}

int main(int argc, char **argv) {
    const char *nv = getenv("AIL_AUDIO_NULL");
    null_mode = nv && *nv && strcmp(nv, "0") != 0;
    for (int i = 1; i < argc; i++) if (strcmp(argv[i], "--null") == 0) null_mode = 1;
    const char *fv = getenv("AIL_AUDIO_FAKE");
    fake_mode = !null_mode && fv && strcmp(fv, "1") == 0;

    setvbuf(stdout, NULL, _IOLBF, 0);
    puts("ready");
    char *line = NULL;
    size_t cap = 0;
    while (getline(&line, &cap, stdin) >= 0) {
        char verb[16] = "";
        long a = 0, b = 0, c = 0;
        int off = 0;
        if (sscanf(line, "%15s", verb) < 1) { puts("error unknown request"); continue; }
        if (strcmp(verb, "play") == 0 && sscanf(line, "play %ld %ld %n", &a, &b, &off) >= 2 && a > 0 && b > 0) {
            const char *b64 = line + off;
            uint8_t *pcm = malloc(strlen(b64) / 4 * 3 + 3);
            long n = pcm ? b64decode(b64, pcm) : -1;
            if (n < 0) puts("error bad audio data");
            else play((unsigned)a, (unsigned)b, pcm, n);
            free(pcm);
        } else if (strcmp(verb, "rec") == 0 && sscanf(line, "rec %ld %ld %ld", &a, &b, &c) == 3 && b > 0 && c > 0) {
            record(a, (unsigned)b, (unsigned)c);
        } else if (strcmp(verb, "open_stream") == 0 && sscanf(line, "open_stream %ld %ld", &a, &b) == 2 && a > 0 && b > 0) {
            stream_open((unsigned)a, (unsigned)b);
        } else if (fake_mode && (strcmp(verb, "unplug") == 0 || strcmp(verb, "plug") == 0)) {
            pthread_mutex_lock(&S.mu);
            fake_plugged = verb[0] == 'p';
            if (!fake_plugged && S.open && !S.gone) lose();
            pthread_mutex_unlock(&S.mu);
            puts("ok");
        } else if (strcmp(verb, "close_stream") == 0 && S.open) {
            stream_close();
            puts("ok");
        } else if (S.open && strcmp(verb, "write") == 0) {
            sscanf(line, "write %n", &off);
            if (stream_write(line + off, 0)) stream_cmd("clock");
        } else if (S.open && strcmp(verb, "writef") == 0) {
            sscanf(line, "writef %n", &off);
            if (stream_write(line + off, 1)) stream_cmd("clock");
        } else if (S.open && (strcmp(verb, "clock") == 0 || strcmp(verb, "pause") == 0 ||
                              strcmp(verb, "resume") == 0 || strcmp(verb, "flush") == 0)) {
            stream_cmd(verb);
        } else if (strcmp(verb, "open_input") == 0 && sscanf(line, "open_input %ld %ld", &a, &b) == 2 && a > 0 && b > 0) {
            input_open((unsigned)a, (unsigned)b);
        } else if (strcmp(verb, "read") == 0 && I.open) {
            input_read();
        } else if (strcmp(verb, "close_input") == 0 && I.open) {
            input_close();
            puts("ok");
        } else if (strcmp(verb, "read") == 0 || strcmp(verb, "close_input") == 0) {
            puts("error no input open");
        } else if (strncmp(verb, "close_stream", 12) == 0 || strcmp(verb, "write") == 0 || strcmp(verb, "writef") == 0 ||
                   strcmp(verb, "clock") == 0 || strcmp(verb, "pause") == 0 ||
                   strcmp(verb, "resume") == 0 || strcmp(verb, "flush") == 0) {
            puts("error no stream open");
        } else {
            puts("error unknown request");
        }
    }
    stream_close();
    input_close();
    free(line);
    return 0;
}
