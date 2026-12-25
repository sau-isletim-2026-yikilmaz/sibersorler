/* utils.h - zaman, uyku, trim, log */

#ifndef UTILS_H
#define UTILS_H

#include <time.h>

double now_ms(void);    // süre ölçmek için, ms
void sleep_ms(long ms); // sleep() saniyelik olduğu için nanosleep kullanıyor
void abs_timeout(struct timespec *ts, long ms); // timedlock/timedwait için şu an + ms
char *str_trim(char *s); // baştaki ve sondaki boşlukları siler

void log_baslat(int sessiz); // sessiz=1: sadece önemli satırlar
// onemli=1 olanlar -q ile de yazılır, tur satır etiketi (URETIM, SENKRON...)
void log_yaz(int onemli, const char *tur, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));

#endif
