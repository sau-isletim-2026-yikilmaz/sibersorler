/* utils.c - zaman, uyku, trim, log */
#include "utils.h"

#include <ctype.h>
#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

// süre ölçmek için. MONOTONIC, sistem saati değiştirilse bile geri gitmiyor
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
    // sinyal gelirse kalan süre kadar devam et
    while (nanosleep(&req, &rem) == -1 && errno == EINTR)
        req = rem;
}

// şu andan ms kadar sonrası. timedlock ve timedwait bitiş anını REALTIME saatiyle istiyor,
// o yüzden burada now_ms'teki saat kullanılmıyor
void abs_timeout(struct timespec *ts, long ms)
{
    clock_gettime(CLOCK_REALTIME, ts);
    ts->tv_sec += ms / 1000;
    ts->tv_nsec += (ms % 1000) * 1000000L;
    if (ts->tv_nsec >= 1000000000L) {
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

// log
static pthread_mutex_t log_mtx = PTHREAD_MUTEX_INITIALIZER;
static double log_t0 = 0;
static int log_sessiz = 0;

void log_baslat(int sessiz)
{
    log_t0 = now_ms();
    log_sessiz = sessiz;
}

// bütün loglar buradan geçiyor. Kilit sayesinde satırlar birbirine karışmıyor
void log_yaz(int onemli, const char *tur, const char *fmt, ...)
{
    va_list ap;

    if (log_sessiz && !onemli)
        return;

    // log_mtx tutulurken başka kilit alınmıyor, yoksa loglama da kilitlenebilir
    pthread_mutex_lock(&log_mtx);
    printf("[%8.3fs] %-10s ", (now_ms() - log_t0) / 1000.0, tur);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
    if (onemli)
        fflush(stdout); // kilitlenme gibi önemli satırlar hemen görünsün
    pthread_mutex_unlock(&log_mtx);
}
