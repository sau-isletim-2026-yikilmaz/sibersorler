/* producer.c - üretici */
#include "producer.h"
#include "buffer.h"
#include "common/utils.h"
#include "system.h"

#include <stdlib.h>

// döngü: aralık kadar bekle, sayı üret, tampona koy.
// Tampon doluysa buffer_put'un içinde bekliyor
void *producer_thread(void *arg)
{
    worker_t *w = (worker_t *)arg;
    system_t *s = w->sys;
    buffer_t *out = &s->bufs[w->out_buf];

    while (s->running) {
        item_t it;
        int occ = 0;

        sleep_ms(w->period_ms); // üretim aralığı
        if (!s->running)
            break;

        it.value = rand_r(&w->rng) % 1000;
        if (buffer_put(out, it, w, &occ) != OP_OK)
            break; // süre doldu

        w->st.produced++;
        log_yaz(0, "URETIM", "%s uretti: %d -> %s [%d/%d]", w->id, it.value, out->name, occ, out->capacity);
    }
    return NULL;
}
