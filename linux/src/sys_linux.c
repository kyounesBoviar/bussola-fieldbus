/* sys_linux.c - clock, sleep, keyboard poll and system identity on Linux. */
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif
#include "../../common/platform/platform.h"

#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/utsname.h>
#include <time.h>
#include <unistd.h>

uint32_t bs_plat_ms(void)
{
    struct timespec ts;
    (void)clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)((uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u);
}

void bs_plat_sleep_ms(uint32_t ms)
{
    struct timespec ts;
    ts.tv_sec = (time_t)(ms / 1000u);
    ts.tv_nsec = (long)(ms % 1000u) * 1000000L;
    (void)nanosleep(&ts, NULL);
}

int bs_plat_key_pressed(void)
{
    struct pollfd p;
    p.fd = STDIN_FILENO; p.events = POLLIN; p.revents = 0;
    if (poll(&p, 1, 0) > 0) {
        char line[256];
        if (fgets(line, sizeof(line), stdin) == NULL) return 1;
        return 1;
    }
    return 0;
}

const char *bs_plat_os_id(void) { return "linux"; }

void bs_plat_os_version(char *out, size_t n)
{
    FILE *f = fopen("/etc/os-release", "r");
    char line[256];
    out[0] = '\0';
    if (f != NULL) {
        while (fgets(line, sizeof(line), f) != NULL) {
            if (strncmp(line, "PRETTY_NAME=", 12) == 0) {
                char *v = line + 12;
                size_t l;
                if (*v == '"') v++;
                l = strcspn(v, "\"\n");
                v[l] = '\0';
                snprintf(out, n, "%s", v);
                break;
            }
        }
        fclose(f);
    }
    if (out[0] == '\0') {
        struct utsname u;
        if (uname(&u) == 0) snprintf(out, n, "%s %s", u.sysname, u.release);
    }
}

const char *bs_plat_arch(void)
{
#if defined(__aarch64__)
    return "arm64";
#elif defined(__x86_64__)
    return "x86_64";
#elif defined(__i386__)
    return "x86";
#elif defined(__arm__)
    return "arm";
#else
    return "unknown";
#endif
}

void bs_plat_utc_now(char *out, size_t n)
{
    time_t t = time(NULL);
    struct tm g;
    (void)gmtime_r(&t, &g);
    (void)strftime(out, n, "%Y-%m-%dT%H:%M:%SZ", &g);
}

/* ---- threads (POSIX) ---------------------------------------------------- */
#include <pthread.h>
#include <stdlib.h>

struct bs_mutex { pthread_mutex_t m; };
typedef struct { void (*fn)(void *); void *arg; } bs_thread_start_t;

static void *bs_thread_tramp(void *p)
{
    bs_thread_start_t st = *(bs_thread_start_t *)p;
    free(p);
    st.fn(st.arg);
    return NULL;
}

int bs_plat_thread_start(void (*fn)(void *arg), void *arg)
{
    pthread_t t;
    bs_thread_start_t *st = (bs_thread_start_t *)malloc(sizeof(*st));
    if (st == NULL) return -9;
    st->fn = fn; st->arg = arg;
    if (pthread_create(&t, NULL, bs_thread_tramp, st) != 0) { free(st); return -8; }
    (void)pthread_detach(t);
    return 0;
}

bs_mutex_t *bs_plat_mutex_new(void)
{
    bs_mutex_t *m = (bs_mutex_t *)malloc(sizeof(*m));
    if (m != NULL && pthread_mutex_init(&m->m, NULL) != 0) { free(m); m = NULL; }
    return m;
}
void bs_plat_mutex_lock(bs_mutex_t *m) { (void)pthread_mutex_lock(&m->m); }
void bs_plat_mutex_unlock(bs_mutex_t *m) { (void)pthread_mutex_unlock(&m->m); }
void bs_plat_mutex_free(bs_mutex_t *m) { if (m != NULL) { (void)pthread_mutex_destroy(&m->m); free(m); } }
