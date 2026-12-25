/* types.h - ortak tipler */
#ifndef TYPES_H
#define TYPES_H

#include <pthread.h>

#include "config.h"

// bekleyebilen fonksiyonların sonucu
typedef enum {
    OP_OK = 0,
    OP_STOPPED, // süre doldu, thread çıkmalı
    OP_ERROR
} op_result_t;

// tampondaki öğe
typedef struct {
    int value;
    double enq_ms; // tampona girdiği an, ne kadar beklediğini bulmak için
} item_t;

// her thread sadece kendininkini yazıyor, main de join'den sonra okuyor.
// O yüzden kilit gerekmiyor
typedef struct {
    long produced;
    long consumed;
    double wait_full_ms;  // tampon doluyken beklenen
    double wait_empty_ms; // tampon boşken beklenen
    double lock_wait_ms;  // kilit için beklenen
    double item_wait_ms;  // aldığı öğelerin tamponda beklediği toplam
    long item_cnt;
} worker_stats_t;

struct system;

// üretici veya tüketici
typedef struct worker {
    int idx;
    char id[NAME_LEN]; // P1, C3 ...
    role_t role;
    int in_buf;        // -1: yok
    int out_buf;       // -1: yok
    long period_ms;    // üretim aralığı ya da işlem süresi
    pthread_t tid;
    int started;
    unsigned int rng;  // rand_r tohumu
    worker_stats_t st;
    struct system *sys;
} worker_t;

#endif
