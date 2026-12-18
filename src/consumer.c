/*
 * consumer.c - Tüketici ve aktarıcı tüketici iş parçacığının gerçekleştirimi
 */
#include "consumer.h"
#include "buffer.h"
#include "common/utils.h"
#include "system.h"

/* Tüketilen öğenin tamponda ne kadar beklediğini istatistiğe ekler */
static void record_item_wait(worker_t *w, const item_t *it)
{
    w->st.item_wait_ms += now_ms() - it->enq_ms;
    w->st.item_cnt++;
}

/*
 * Normal mod: aynı anda yalnızca tek kilit tutulur (kilitlenme oluşmaz).
 *   1) girdi tamponundan al  2) işlem süresi kadar uyu  3) aktarıcıysa çıktıya ekle
 */
static op_result_t consume_safe(worker_t *w)
{
    system_t *s = w->sys;
    buffer_t *in = &s->bufs[w->in_buf];
    item_t it;
    int occ = 0;
    op_result_t r;

    r = buffer_get(in, &it, w, &occ);
    if (r != OP_OK)
        return r;
    w->st.consumed++;
    record_item_wait(w, &it);
    log_yaz(0, "TUKETIM", "%s tuketti: %d <- %s [%d/%d]", w->id, it.value, in->name, occ, in->capacity);

    sleep_ms(w->period_ms); /* hesaplama simülasyonu */

    if (w->out_buf >= 0) {
        buffer_t *out = &s->bufs[w->out_buf];
        it.value = (it.value + 1) % 1000; /* "işlenmiş" veri */
        r = buffer_put(out, it, w, &occ);
        if (r != OP_OK)
            return r;
        w->st.produced++;
        log_yaz(0, "URETIM", "%s uretti (aktarim): %d -> %s [%d/%d]", w->id, it.value, out->name, occ,
                out->capacity);
    }
    return OP_OK;
}

/*
 * deadlock:1 modu (yalnızca aktarıcılar): girdi kilidi tutulurken çıktı kilidi
 * istenir ("tut ve bekle"). Coffman'ın dört koşulu (karşılıklı dışlama, tut ve
 * bekle, geri alınamazlık, döngüsel bekleme) sağlanabildiği için kilitlenme olur.
 */
static op_result_t consume_atomic(worker_t *w)
{
    system_t *s = w->sys;
    buffer_t *in = &s->bufs[w->in_buf];
    buffer_t *out = &s->bufs[w->out_buf];
    item_t it;
    op_result_t r;

    /* 1) Girdi kilidini al, öğe gelene kadar bekle ve öğeyi çıkar */
    if ((r = buffer_lock(in, w)) != OP_OK)
        return r;
    if ((r = buffer_wait_not_empty(in, w)) != OP_OK) {
        buffer_unlock(in, w);
        return r;
    }
    it = buffer_remove_locked(in);
    record_item_wait(w, &it);
    w->st.consumed++;
    log_yaz(0, "TUKETIM", "%s aldi: %d <- %s (%s tutuluyor, %s istenecek)", w->id, it.value, in->name,
            in->lock_name, out->lock_name);

    /* 2) Kilit tutulurken kısa işlem: çakışma penceresini büyütür */
    sleep_ms(LOCKHOLD_MS);
    it.value = (it.value + 1) % 1000;

    /* 3) Girdi kilidi hâlâ tutulurken çıktı kilidini iste */
    if ((r = buffer_lock(out, w)) != OP_OK) {
        buffer_unlock(in, w);
        return r;
    }
    if ((r = buffer_wait_not_full(out, w)) != OP_OK) {
        buffer_unlock(out, w);
        buffer_unlock(in, w);
        return r;
    }
    buffer_insert_locked(out, it);
    w->st.produced++;
    log_yaz(0, "URETIM", "%s uretti (aktarim): %d -> %s [%d/%d]", w->id, it.value, out->name, out->count,
            out->capacity);

    /* 4) Kilitleri alınış sırasının tersiyle bırak */
    buffer_unlock(out, w);
    buffer_unlock(in, w);

    sleep_ms(w->period_ms); /* hesaplama simülasyonu */
    return OP_OK;
}

void *consumer_thread(void *arg)
{
    worker_t *w = (worker_t *)arg;
    int atomic_mode = w->sys->cfg.atomic_transfer && w->out_buf >= 0;

    while (w->sys->running) {
        op_result_t r = atomic_mode ? consume_atomic(w) : consume_safe(w);
        if (r != OP_OK)
            break; /* süre doldu veya hata */
    }
    return NULL;
}
