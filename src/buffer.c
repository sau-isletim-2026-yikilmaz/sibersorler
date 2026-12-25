/* buffer.c - sınırlı tampon */
#include "buffer.h"
#include "common/utils.h"
#include "deadlock.h"
#include "system.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

int buffer_init(buffer_t *b, int id, const char *name, int capacity)
{
    b->id = id;
    snprintf(b->name, NAME_LEN, "%s", name);
    snprintf(b->lock_name, sizeof(b->lock_name), "R_%s", name);
    b->capacity = capacity;
    b->slots = calloc(capacity, sizeof(item_t));
    if (b->slots == NULL)
        return -1;
    if (pthread_mutex_init(&b->mtx, NULL) != 0 || pthread_cond_init(&b->not_full, NULL) != 0 ||
        pthread_cond_init(&b->not_empty, NULL) != 0)
        return -1;
    return 0;
}

void buffer_destroy(buffer_t *b)
{
    pthread_cond_destroy(&b->not_full);
    pthread_cond_destroy(&b->not_empty);
    pthread_mutex_destroy(&b->mtx);
    free(b->slots);
}

// süre dolunca yarım kalan bekleme sadece end_ms'ye kadar sayılıyor,
// thread'in durmayı fark etmesi için geçen birkaç ms eklenmesin diye
static double stopped_wait(const worker_t *w, double t0)
{
    double end = w->sys->end_ms;
    double d = ((end > 0 && end < now_ms()) ? end : now_ms()) - t0;
    return d > 0 ? d : 0;
}

// kilidi alır. Başkasındaysa kısa süreli denemelerle bekler (WAIT_SLICE_MS),
// böylece kilitlenme olsa bile süre dolunca çıkabiliyoruz
op_result_t buffer_lock(buffer_t *b, worker_t *w)
{
    double t0 = now_ms(), waited;
    int contended = 0;

    // önce beklemeden dene
    if (pthread_mutex_trylock(&b->mtx) != 0) {
        // kilit başkasında, grafiğe istek kenarı ekle (T -> R)
        contended = 1;
        dl_lock_request(w->idx, b->id);
        log_yaz(0, "SENKRON", "%s, %s kilidini istedi -> mesgul, bekliyor", w->id, b->lock_name);
        for (;;) {
            struct timespec ts;
            int rc;
            if (!w->sys->running) { // süre doldu
                dl_lock_cancel(w->idx);
                w->st.lock_wait_ms += stopped_wait(w, t0);
                return OP_STOPPED;
            }
            abs_timeout(&ts, WAIT_SLICE_MS);
            rc = pthread_mutex_timedlock(&b->mtx, &ts);
            if (rc == 0 && !w->sys->running) {
                // kilit süre dolduktan sonra geldi (kilitlenenler kapanırken bıraktı),
                // sayarsak ortalama bozuluyor, o yüzden hemen bırakıyoruz
                dl_lock_cancel(w->idx);
                pthread_mutex_unlock(&b->mtx);
                w->st.lock_wait_ms += stopped_wait(w, t0);
                return OP_STOPPED;
            }
            if (rc == 0)
                break;
            if (rc != ETIMEDOUT) {
                dl_lock_cancel(w->idx);
                log_yaz(1, "HATA", "%s: %s alinamadi (kod %d)", w->id, b->lock_name, rc);
                return OP_ERROR;
            }
        }
    }

    // kilit alındı (R -> T)
    waited = now_ms() - t0;
    dl_lock_acquired(w->idx, b->id);
    b->lock_acq++;
    b->lock_contended += contended;
    b->lock_wait_ms += waited;
    w->st.lock_wait_ms += waited;
    log_yaz(0, "SENKRON", "%s, %s kilidini aldi (bekleme %.3f ms)", w->id, b->lock_name, waited);
    return OP_OK;
}

void buffer_unlock(buffer_t *b, worker_t *w)
{
    // önce grafikten sil. Tersi olursa bıraktığımız kilit bir an hâlâ bizde görünür
    dl_lock_released(w->idx, b->id);
    log_yaz(0, "SENKRON", "%s, %s kilidini birakti", w->id, b->lock_name);
    pthread_mutex_unlock(&b->mtx);
}

// kilit tutulurken çağrılır. cond_timedwait beklerken mutex'i bırakıp uyanınca geri alıyor.
// Boşuna uyanma (spurious wakeup) olabildiği için koşula if ile değil while ile bakılıyor
static op_result_t wait_for(buffer_t *b, worker_t *w, int want_space)
{
    pthread_cond_t *cv = want_space ? &b->not_full : &b->not_empty;
    op_result_t r = OP_OK;
    double t0, waited;

#define BLOCKED() (want_space ? b->count >= b->capacity : b->count == 0)
    if (!BLOCKED())
        return OP_OK;

    t0 = now_ms();
    dl_cond_wait_begin(w->idx, b->id, want_space ? WK_DOLU : WK_BOS);
    log_yaz(0, "BEKLEME", "%s: %s %s (%d/%d) -> %s birakilip bekleniyor", w->id, b->name,
            want_space ? "DOLU" : "BOS", b->count, b->capacity, b->lock_name);

    while (BLOCKED()) {
        struct timespec ts;
        if (!w->sys->running) {
            r = OP_STOPPED;
            break;
        }
        abs_timeout(&ts, WAIT_SLICE_MS);
        pthread_cond_timedwait(cv, &b->mtx, &ts);
    }
#undef BLOCKED
    // koşul kapanış sırasında sağlandıysa da işlem yapma, ölçüm bitti
    if (!w->sys->running)
        r = OP_STOPPED;

    dl_cond_wait_end(w->idx, b->id); // mutex yine bizde
    waited = (r == OP_STOPPED) ? stopped_wait(w, t0) : now_ms() - t0;
    if (want_space)
        w->st.wait_full_ms += waited;
    else
        w->st.wait_empty_ms += waited;
    if (r == OP_OK)
        log_yaz(0, "BEKLEME", "%s: %s %s, %s geri alindi (%.2f ms bekledi)", w->id, b->name,
                want_space ? "yer acildi" : "oge geldi", b->lock_name, waited);
    return r;
}

op_result_t buffer_wait_not_full(buffer_t *b, worker_t *w)
{
    return wait_for(b, w, 1);
}

op_result_t buffer_wait_not_empty(buffer_t *b, worker_t *w)
{
    return wait_for(b, w, 0);
}

// sona ekler, dizi bitince başa döner (dairesel). Kilit tutulurken çağrılmalı
void buffer_insert_locked(buffer_t *b, item_t it)
{
    it.enq_ms = now_ms();
    b->slots[b->tail] = it;
    b->tail = (b->tail + 1) % b->capacity;
    b->count++;
    b->total_put++;
    pthread_cond_signal(&b->not_empty); // bekleyen tüketiciyi uyandır
}

// en eski öğeyi baştan alır (FIFO). Kilit tutulurken çağrılmalı
item_t buffer_remove_locked(buffer_t *b)
{
    item_t it = b->slots[b->head];
    b->head = (b->head + 1) % b->capacity;
    b->count--;
    b->total_get++;
    pthread_cond_signal(&b->not_full); // bekleyen üreticiyi uyandır
    return it;
}

// kilidi al, yer yoksa bekle, ekle, bırak. occ: ekledikten sonraki doluluk
op_result_t buffer_put(buffer_t *b, item_t it, worker_t *w, int *occ)
{
    op_result_t r = buffer_lock(b, w);
    if (r != OP_OK)
        return r;
    // kritik bölge
    r = buffer_wait_not_full(b, w);
    if (r == OP_OK) {
        buffer_insert_locked(b, it);
        *occ = b->count;
    }
    buffer_unlock(b, w);
    return r;
}

// buffer_put'un tersi: öğe yoksa bekle, al, bırak
op_result_t buffer_get(buffer_t *b, item_t *out, worker_t *w, int *occ)
{
    op_result_t r = buffer_lock(b, w);
    if (r != OP_OK)
        return r;
    // kritik bölge
    r = buffer_wait_not_empty(b, w);
    if (r == OP_OK) {
        *out = buffer_remove_locked(b);
        *occ = b->count;
    }
    buffer_unlock(b, w);
    return r;
}
