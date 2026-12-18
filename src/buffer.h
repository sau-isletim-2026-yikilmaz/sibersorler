/*
 * buffer.h - Paylaşılan sınırlı tampon (bounded buffer)
 *
 * Sabit kapasiteli dairesel dizi (FIFO). Eşzamanlı erişim şu araçlarla korunur:
 *   mtx       : karşılıklı dışlama (mutual exclusion) - kilidin adı R_<tampon>
 *   not_full  : "tamponda boş yer açıldı" koşul değişkeni (üreticiler bekler)
 *   not_empty : "tampona öğe eklendi" koşul değişkeni (tüketiciler bekler)
 * head, tail, count ve slots yalnızca mtx tutulurken değiştirilir (kritik bölge).
 */
#ifndef BUFFER_H
#define BUFFER_H

#include <pthread.h>

#include "config.h"
#include "types.h"

#define WAIT_SLICE_MS 20 /* zaman aşımlı beklemelerde durum kontrol aralığı */

typedef struct buffer {
    int id;                    /* tampon indeksi = kaynak (kilit) numarası */
    char name[NAME_LEN];       /* "A"   */
    char lock_name[NAME_LEN + 2]; /* "R_A" ("R_" öneki için +2) */
    int capacity;

    item_t *slots;             /* dairesel dizi                 */
    int head;                  /* sıradaki çıkarılacak konum    */
    int tail;                  /* sıradaki eklenecek konum      */
    int count;                 /* mevcut öğe sayısı             */

    pthread_mutex_t mtx;
    pthread_cond_t not_full;
    pthread_cond_t not_empty;

    /* İstatistikler (mtx tutulurken güncellenir) */
    long total_put, total_get;
    long lock_acq;             /* kilit alma sayısı                     */
    long lock_contended;       /* kilit meşgul bulunup beklenen sayı     */
    double lock_wait_ms;       /* kilit için beklenen toplam süre        */
} buffer_t;

int buffer_init(buffer_t *b, int id, const char *name, int capacity);
void buffer_destroy(buffer_t *b);

/* Kilit alma / bırakma: loglanır ve kilitlenme dedektörüne bildirilir.
 * Kilit meşgulse pthread_mutex_timedlock ile dilimler halinde beklenir; böylece
 * kilitlenme olsa bile süre dolunca OP_STOPPED ile çıkılabilir. */
op_result_t buffer_lock(buffer_t *b, worker_t *w);
void buffer_unlock(buffer_t *b, worker_t *w);

/* Kilit TUTULURKEN çağrılır: koşul sağlanana kadar koşul değişkeninde bekler */
op_result_t buffer_wait_not_full(buffer_t *b, worker_t *w);
op_result_t buffer_wait_not_empty(buffer_t *b, worker_t *w);

/* Kilit TUTULURKEN çağrılır: öğe ekler/çıkarır ve ilgili koşulu sinyaller */
void buffer_insert_locked(buffer_t *b, item_t it);
item_t buffer_remove_locked(buffer_t *b);

/* Tek çağrıda: kilitle -> bekle -> ekle/çıkar -> bırak.
 * occ: işlemden sonraki doluluk (log için) */
op_result_t buffer_put(buffer_t *b, item_t it, worker_t *w, int *occ);
op_result_t buffer_get(buffer_t *b, item_t *out, worker_t *w, int *occ);

#endif /* BUFFER_H */
