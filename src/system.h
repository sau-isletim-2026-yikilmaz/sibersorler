/*
 * system.h - Simülasyon sisteminin bütününü temsil eden yapı
 */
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

    volatile int running;      /* 1: çalışıyor, 0: tüm iş parçacıkları dursun */
    double start_ms, end_ms;   /* ölçüm penceresi                             */

    int deadlocks;             /* tespit edilen kilitlenme (yalnızca dedektör yazar) */
    double first_deadlock_ms;  /* ilk kilitlenmenin tespit anı (0: yok)       */

    pthread_t monitor_tid;     /* kilitlenme dedektörü iş parçacığı           */
    int monitor_started;
} system_t;

int system_init(system_t *s, const config_t *cfg);  /* tamponları ve iş parçacıklarını hazırla */
int system_start(system_t *s);                      /* tüm iş parçacıklarını başlat */
void system_stop(system_t *s);                      /* durdur ve hepsini bekle (join) */
void system_destroy(system_t *s);                   /* kaynakları serbest bırak */

#endif /* SYSTEM_H */
