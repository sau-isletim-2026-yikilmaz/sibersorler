/*
 * utils.c - Ortak yardımcı fonksiyonların gerçekleştirimi
 */
#include "utils.h"

#include <ctype.h>
#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

void sleep_ms(long ms)
{
    struct timespec req, rem;

    if (ms <= 0)
        return;
    req.tv_sec = ms / 1000;
    req.tv_nsec = (ms % 1000) * 1000000L;
    /* Uyku bir sinyalle bölünürse kalan süre kadar uyumaya devam et */
    while (nanosleep(&req, &rem) == -1 && errno == EINTR)
        req = rem;
}

void abs_timeout(struct timespec *ts, long ms)
{
    clock_gettime(CLOCK_REALTIME, ts);
    ts->tv_sec += ms / 1000;
    ts->tv_nsec += (ms % 1000) * 1000000L;
    if (ts->tv_nsec >= 1000000000L) { /* nanosaniye taşmasını saniyeye aktar */
        ts->tv_sec++;
        ts->tv_nsec -= 1000000000L;
    }
}

char *str_trim(char *s)
{
    char *end;

    while (isspace((unsigned char)*s))
        s++;
    end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1]))
        *--end = '\0';
    return s;
}

/* ---------------- Loglama ---------------- */
static pthread_mutex_t log_mtx = PTHREAD_MUTEX_INITIALIZER;
static double log_t0 = 0;
static int log_sessiz = 0;

void log_baslat(int sessiz)
{
    log_t0 = now_ms();
    log_sessiz = sessiz;
}

void log_yaz(int onemli, const char *tur, const char *fmt, ...)
{
    va_list ap;

    if (log_sessiz && !onemli)
        return;

    /* Kilit sırası kuralı: log_mtx her zaman en son alınan kilittir; içerideyken
     * başka kilit istenmez. Böylece loglama kilitlenmeye yol açamaz. */
    pthread_mutex_lock(&log_mtx);
    printf("[%8.3fs] %-10s ", (now_ms() - log_t0) / 1000.0, tur);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
    if (onemli)
        fflush(stdout); /* önemli satırlar (ör. kilitlenme) hemen görünsün */
    pthread_mutex_unlock(&log_mtx);
}
