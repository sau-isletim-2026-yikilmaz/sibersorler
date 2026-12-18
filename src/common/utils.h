/*
 * utils.h - Ortak yardımcı fonksiyonlar
 *
 * Zaman ölçümü, milisaniye hassasiyetinde uyuma, zaman aşımlı bekleme için
 * mutlak zaman hesabı, metin temizleme ve iş parçacığı güvenli loglama.
 */
#ifndef UTILS_H
#define UTILS_H

#include <time.h>

/* Monoton saatten milisaniye cinsinden zaman (süre ölçümleri için) */
double now_ms(void);

/* Çağıran iş parçacığını ms milisaniye uyutur. sleep() saniye hassasiyetinde
 * olduğu için milisaniyelik zamanlamada nanosleep() kullanılır. */
void sleep_ms(long ms);

/* pthread_mutex_timedlock / pthread_cond_timedwait için "şu andan ms sonra"
 * anlamına gelen mutlak zaman aşımını hesaplar */
void abs_timeout(struct timespec *ts, long ms);

/* Metnin başındaki ve sonundaki boşlukları yerinde siler */
char *str_trim(char *s);

/* Loglayıcıyı başlatır. sessiz=1 ise yalnızca "önemli" satırlar yazılır. */
void log_baslat(int sessiz);

/* Zaman damgalı log satırı yazar. Satırlar tek bir mutex ile korunduğu için
 * farklı iş parçacıklarının çıktıları birbirine karışmaz.
 *   onemli : 1 ise -q (sessiz) modda da yazılır
 *   tur    : olay türü etiketi (URETIM, TUKETIM, SENKRON, KILITLENME ...) */
void log_yaz(int onemli, const char *tur, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));

#endif /* UTILS_H */
