/* system.c - sistemi kurar, başlatır, durdurur */
#include "system.h"
#include "common/utils.h"
#include "consumer.h"
#include "deadlock.h"
#include "producer.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

// ayarları kopyalar, tamponları ve thread bilgilerini hazırlar. Thread'ler burada açılmıyor
int system_init(system_t *s, const config_t *cfg)
{
    memset(s, 0, sizeof(*s));
    s->cfg = *cfg;

    s->nbufs = cfg->nbufs;
    for (int i = 0; i < cfg->nbufs; i++)
        if (buffer_init(&s->bufs[i], i, cfg->bufs[i].name, cfg->bufs[i].capacity) != 0) {
            fprintf(stderr, "%s tamponu olusturulamadi\n", cfg->bufs[i].name);
            return -1;
        }

    s->nworkers = cfg->nworkers;
    for (int i = 0; i < cfg->nworkers; i++) {
        worker_t *w = &s->workers[i];
        const worker_cfg_t *c = &cfg->workers[i];
        w->idx = i;
        snprintf(w->id, NAME_LEN, "%s", c->id);
        w->role = c->role;
        w->in_buf = c->in_buf;
        w->out_buf = c->out_buf;
        w->period_ms = c->period_ms;
        w->rng = (unsigned int)(time(NULL) + i); // her thread'e farklı tohum
        w->sys = s;
    }
    dl_init(s);
    return 0;
}

// önce izleme thread'i açılıyor ki baştaki kilitlenmeyi de kaçırmasın,
// sonra üretici ve tüketiciler
int system_start(system_t *s)
{
    s->start_ms = now_ms();
    s->running = 1;

    if (pthread_create(&s->monitor_tid, NULL, dl_monitor_thread, s) != 0)
        return -1;
    s->monitor_started = 1;

    for (int i = 0; i < s->nworkers; i++) {
        worker_t *w = &s->workers[i];
        if (pthread_create(&w->tid, NULL, w->role == ROLE_PRODUCER ? producer_thread : consumer_thread, w) != 0) {
            log_yaz(1, "HATA", "%s is parcacigi olusturulamadi", w->id);
            return -1;
        }
        w->started = 1;
    }
    log_yaz(1, "SISTEM", "%d is parcacigi baslatildi", s->nworkers);
    return 0;
}

// sırayla: ölçümü bitir, running'i kapat, bekleyenleri uyandır, hepsinin bitmesini bekle
void system_stop(system_t *s)
{
    s->end_ms = now_ms(); // ölçüm burada bitiyor
    s->running = 0;
    log_yaz(1, "SISTEM", "Calisma suresi doldu; is parcaciklari durduruluyor");

    // bekleyenleri uyandır (zaten 20 ms'de bir kendileri de bakıyor)
    for (int i = 0; i < s->nbufs; i++) {
        pthread_cond_broadcast(&s->bufs[i].not_full);
        pthread_cond_broadcast(&s->bufs[i].not_empty);
    }
    for (int i = 0; i < s->nworkers; i++)
        if (s->workers[i].started)
            pthread_join(s->workers[i].tid, NULL);
    if (s->monitor_started)
        pthread_join(s->monitor_tid, NULL);
    log_yaz(1, "SISTEM", "Tum is parcaciklari sonlandi");
}

void system_destroy(system_t *s)
{
    for (int i = 0; i < s->nbufs; i++)
        buffer_destroy(&s->bufs[i]);
}
