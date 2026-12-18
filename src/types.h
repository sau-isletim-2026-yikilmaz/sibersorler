/*
 * types.h - Ortak veri tipleri
 */
#ifndef TYPES_H
#define TYPES_H

#include <pthread.h>

#include "config.h"

/* Engelleyici işlemlerin sonucu */
typedef enum {
    OP_OK = 0,   /* işlem tamamlandı                     */
    OP_STOPPED,  /* çalışma süresi doldu, iş parçacığı çıkmalı */
    OP_ERROR     /* beklenmeyen hata                     */
} op_result_t;

/* Tamponlarda taşınan öğe */
typedef struct {
    int value;      /* üretilen tamsayı                           */
    double enq_ms;  /* tampona girdiği an (bekleme süresi ölçümü) */
} item_t;

/* İş parçacığı istatistikleri. Yalnızca sahibi olan iş parçacığı yazar,
 * ana iş parçacığı pthread_join sonrasında okur; bu yüzden kilit gerekmez. */
typedef struct {
    long produced;        /* tampona eklenen öğe                  */
    long consumed;        /* tampondan alınan öğe                 */
    double wait_full_ms;  /* "tampon dolu" diye beklenen süre     */
    double wait_empty_ms; /* "tampon boş" diye beklenen süre      */
    double lock_wait_ms;  /* mutex almak için beklenen süre       */
    double item_wait_ms;  /* tüketilen öğelerin tamponda bekleme toplamı */
    long item_cnt;
} worker_stats_t;

struct system;

/* Üretici veya tüketici iş parçacığı */
typedef struct worker {
    int idx;             /* sistemdeki sırası                      */
    char id[NAME_LEN];   /* P1, C3 ...                             */
    role_t role;
    int in_buf;          /* girdi tamponu (-1: yok)                */
    int out_buf;         /* çıktı tamponu (-1: yok)                */
    long period_ms;      /* üretim aralığı / işlem süresi          */
    pthread_t tid;
    int started;
    unsigned int rng;    /* rand_r için iş parçacığına özel tohum   */
    worker_stats_t st;
    struct system *sys;
} worker_t;

#endif /* TYPES_H */
