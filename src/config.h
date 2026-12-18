/*
 * config.h - Yapılandırma dosyası ayrıştırıcısı
 *
 * Desteklenen satırlar (ödev belgesindeki örnekle aynı biçim):
 *   A[22]    A tamponunun kapasitesi 22
 *   t:20     çalışma süresi 20 saniye
 *   P1>A     P1 üreticisi A tamponuna üretir
 *   A>C1     C1 tüketicisi A tamponundan tüketir
 *   B>C3>A   C3, B'den tüketir ve işlediği veriyi A'ya üretir (aktarıcı)
 *   P1:2     P1 her 2 ms'de bir üretir / C1:2 her tüketimden sonra 2 ms işlem
 *   deadlock:1  aktarıcılar girdi kilidini tutarken çıktı kilidini ister
 *               (kilitlerin zıt sırada alınması -> yapay kilitlenme, Deney 3)
 *   // veya #   yorum
 * İş parçacığı kimlikleri P<sayı> (üretici) veya C<sayı> (tüketici) biçimindedir.
 */
#ifndef CONFIG_H
#define CONFIG_H

#include <stddef.h>

#define MAX_BUFFERS       16
#define MAX_WORKERS       128
#define NAME_LEN          16
#define MIN_WORKERS       3     /* ödev şartı: en az 3 iş parçacığı             */

#define DETECT_MS         200   /* kilitlenme dedektörünün tarama aralığı (ms)  */
#define WARN_MS           1000  /* bu süreden uzun bloke kalan için uyarı (ms)  */
#define DEFAULT_PERIOD_MS 10    /* süresi verilmeyen iş parçacığı için (ms)     */
#define LOCKHOLD_MS       2     /* deadlock:1 modunda ilk kilit tutulurken işlem */

typedef enum { ROLE_PRODUCER, ROLE_CONSUMER } role_t;

typedef struct {
    char name[NAME_LEN];
    int capacity;
} buffer_cfg_t;

typedef struct {
    char id[NAME_LEN];
    role_t role;
    int in_buf;      /* tükettiği tampon (-1: yok) */
    int out_buf;     /* ürettiği tampon  (-1: yok) */
    long period_ms;  /* üretim aralığı / işlem süresi */
} worker_cfg_t;

typedef struct {
    buffer_cfg_t bufs[MAX_BUFFERS];
    int nbufs;
    worker_cfg_t workers[MAX_WORKERS];
    int nworkers;
    int duration_s;       /* t: çalışma süresi */
    int atomic_transfer;  /* deadlock:1 -> 1 */
} config_t;

/* Dosyayı okur ve doğrular. Başarıda 0, hatada -1 (açıklama err içinde). */
int config_load(const char *path, config_t *cfg, char *err, size_t errlen);

/* Yapılandırmayı tablo halinde ekrana yazar */
void config_print(const config_t *cfg);

#endif /* CONFIG_H */
