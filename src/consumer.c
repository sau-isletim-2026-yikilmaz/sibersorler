/* consumer.c - tüketici ve aktarıcı */
#include "consumer.h"
#include "buffer.h"
#include "common/utils.h"
#include "system.h"

// öğe tamponda ne kadar beklemiş
static void record_item_wait(worker_t *w, const item_t *it)
{
    w->st.item_wait_ms += now_ms() - it->enq_ms;
    w->st.item_cnt++;
}

// normal mod: al, bekle, aktarıcıysa diğer tampona yaz.
// aynı anda tek kilit tutulduğu için kilitlenme olmaz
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

    sleep_ms(w->period_ms); // işlem süresi

    if (w->out_buf >= 0) {
        buffer_t *out = &s->bufs[w->out_buf];
        it.value = (it.value + 1) % 1000; // işlenmiş veri
        r = buffer_put(out, it, w, &occ);
        if (r != OP_OK)
            return r;
        w->st.produced++;
        log_yaz(0, "URETIM", "%s uretti (aktarim): %d -> %s [%d/%d]", w->id, it.value, out->name, occ,
                out->capacity);
    }
    return OP_OK;
}

// deadlock:1 modu: girdi kilidini bırakmadan çıktı kilidini de istiyor (tut ve bekle).
// İki aktarıcı kilitleri zıt sırada isterse Coffman'ın dört koşulu tamamlanıyor
// ve kilitlenme oluyor (Deney 3)
static op_result_t consume_atomic(worker_t *w)
{
    system_t *s = w->sys;
    buffer_t *in = &s->bufs[w->in_buf];
    buffer_t *out = &s->bufs[w->out_buf];
    item_t it;
    op_result_t r;

    // 1) girdi kilidini al, öğeyi çıkar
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

    // 2) kilit elimizdeyken biraz bekle, kilitlenme ihtimali artsın
    sleep_ms(LOCKHOLD_MS);
    it.value = (it.value + 1) % 1000;

    // 3) girdi kilidini bırakmadan çıktı kilidini iste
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

    // 4) kilitleri ters sırayla bırak
    buffer_unlock(out, w);
    buffer_unlock(in, w);

    sleep_ms(w->period_ms); // işlem süresi
    return OP_OK;
}

void *consumer_thread(void *arg)
{
    worker_t *w = (worker_t *)arg;
    int atomic_mode = w->sys->cfg.atomic_transfer && w->out_buf >= 0;

    while (w->sys->running) {
        op_result_t r = atomic_mode ? consume_atomic(w) : consume_safe(w);
        if (r != OP_OK)
            break; // süre doldu veya hata
    }
    return NULL;
}
