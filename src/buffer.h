/* buffer.h - sınırlı tampon (dairesel dizi, FIFO)
 *
 * head, tail, count ve slots sadece mtx tutulurken değişir (kritik bölge). */
#ifndef BUFFER_H
#define BUFFER_H

#include <pthread.h>

#include "config.h"
#include "types.h"

#define WAIT_SLICE_MS 20 // beklerken bu aralıkla süre doldu mu diye bakılıyor, ms

typedef struct buffer {
    int id;                       // kilit numarası da bu
    char name[NAME_LEN];          // "A"
    char lock_name[NAME_LEN + 2]; // "R_A", +2 baştaki R_ için
    int capacity;

    item_t *slots;
    int head;  // buradan çıkarılır
    int tail;  // buraya eklenir
    int count; // içindeki öğe sayısı

    pthread_mutex_t mtx;
    pthread_cond_t not_full;  // üreticiler bunu bekler
    pthread_cond_t not_empty; // tüketiciler bunu bekler

    // istatistikler, bunlar da mtx tutulurken güncelleniyor
    long total_put, total_get;
    long lock_acq;       // kaç kez alındı
    long lock_contended; // kaçında beklemek gerekti
    double lock_wait_ms; // toplam bekleme
} buffer_t;

int buffer_init(buffer_t *b, int id, const char *name, int capacity);
void buffer_destroy(buffer_t *b);

// kilidi alır/bırakır, loglar ve grafiğe işler. timedlock ile kısa kısa beklediği için
// kilitlenme olsa bile süre dolunca OP_STOPPED ile çıkabiliyor
op_result_t buffer_lock(buffer_t *b, worker_t *w);
void buffer_unlock(buffer_t *b, worker_t *w);

// kilit tutulurken çağrılır: yer açılana / öğe gelene kadar bekler
op_result_t buffer_wait_not_full(buffer_t *b, worker_t *w);
op_result_t buffer_wait_not_empty(buffer_t *b, worker_t *w);

// kilit tutulurken çağrılır: ekler/çıkarır ve bekleyeni uyandırır
void buffer_insert_locked(buffer_t *b, item_t it);
item_t buffer_remove_locked(buffer_t *b);

// hepsi bir arada: kilitle, bekle, ekle/çıkar, bırak. occ log için doluluk
op_result_t buffer_put(buffer_t *b, item_t it, worker_t *w, int *occ);
op_result_t buffer_get(buffer_t *b, item_t *out, worker_t *w, int *occ);

#endif
