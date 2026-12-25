/* config.h - yapılandırma dosyası
 *
 *   A[22]       A tamponu, kapasite 22
 *   t:20        çalışma süresi (sn)
 *   P1>A        P1, A'ya üretir
 *   A>C1        C1, A'dan tüketir
 *   B>C3>A      C3, B'den alıp A'ya yazar (aktarıcı)
 *   P1:2        P1'in aralığı 2 ms
 *   deadlock:1  aktarıcılar iki kilidi birden tutar (Deney 3)
 *   // veya #   yorum */
#ifndef CONFIG_H
#define CONFIG_H

#include <stddef.h>

#define MAX_BUFFERS       16
#define MAX_WORKERS       128
#define NAME_LEN          16
#define MIN_WORKERS       3     // ödevde en az 3 isteniyor

#define DETECT_MS         200   // kilitlenme tarama aralığı, ms
#define WARN_MS           1000  // bundan uzun bloke kalana uyarı, ms
#define DEFAULT_PERIOD_MS 10    // süresi yazılmayanlar için, ms
#define LOCKHOLD_MS       2     // deadlock:1 modunda ilk kilitle bekleme, ms

typedef enum { ROLE_PRODUCER, ROLE_CONSUMER } role_t;

typedef struct {
    char name[NAME_LEN];
    int capacity;
} buffer_cfg_t;

typedef struct {
    char id[NAME_LEN];
    role_t role;
    int in_buf;      // tükettiği tampon (-1: yok)
    int out_buf;     // ürettiği tampon (-1: yok)
    long period_ms;  // üretim aralığı ya da işlem süresi
} worker_cfg_t;

typedef struct {
    buffer_cfg_t bufs[MAX_BUFFERS];
    int nbufs;
    worker_cfg_t workers[MAX_WORKERS];
    int nworkers;
    int duration_s;       // t
    int atomic_transfer;  // deadlock:1
} config_t;

// okur ve kontrol eder. Hatada -1 döner, sebebi err'e yazar
int config_load(const char *path, config_t *cfg, char *err, size_t errlen);

void config_print(const config_t *cfg);

#endif
