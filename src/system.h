/* system.h - tamponlar, thread'ler ve ortak durum */
#ifndef SYSTEM_H
#define SYSTEM_H

#include <pthread.h>

#include "buffer.h"
#include "config.h"
#include "types.h"

typedef struct system {
    config_t cfg;
    buffer_t bufs[MAX_BUFFERS];
    int nbufs;
    worker_t workers[MAX_WORKERS];
    int nworkers;

    volatile int running;     // 0 olunca herkes duruyor
    double start_ms, end_ms;  // ölçüm bu ikisinin arasında

    int deadlocks;            // sadece izleme thread'i yazıyor
    double first_deadlock_ms; // ilk kilitlenme ne zaman (0: yok)

    pthread_t monitor_tid;    // izleme thread'i
    int monitor_started;
} system_t;

int system_init(system_t *s, const config_t *cfg); // tamponları ve thread bilgilerini hazırla
int system_start(system_t *s);                     // hepsini başlat
void system_stop(system_t *s);                     // durdur ve bitmelerini bekle
void system_destroy(system_t *s);                  // belleği ve kilitleri temizle

#endif
