/* stats.c - performans özeti */
#include "stats.h"
#include "common/utils.h"

#include <stdio.h>
#include <sys/resource.h>
#include <unistd.h>

static struct rusage ru0, ru1; // başlangıç ve bitiş
static double wall0, wall1;

// CPU kullanımı iki ölçümün farkından bulunuyor: biri başlarken, biri süre dolunca
void stats_cpu_begin(void)
{
    getrusage(RUSAGE_SELF, &ru0);
    wall0 = now_ms();
}

void stats_cpu_end(void)
{
    getrusage(RUSAGE_SELF, &ru1);
    wall1 = now_ms();
}

// kullanıcı + sistem CPU süresi, ms
static double cpu_ms(void)
{
    double u = (ru1.ru_utime.tv_sec - ru0.ru_utime.tv_sec) * 1000.0 +
               (ru1.ru_utime.tv_usec - ru0.ru_utime.tv_usec) / 1000.0;
    double k = (ru1.ru_stime.tv_sec - ru0.ru_stime.tv_sec) * 1000.0 +
               (ru1.ru_stime.tv_usec - ru0.ru_stime.tv_usec) / 1000.0;
    return u + k;
}

// thread'lerin sayaçlarını toplayıp özeti yazdırır. Hepsi bittikten sonra çağrıldığı için
// kilit almadan okuyoruz
void stats_report(const system_t *s)
{
    double sure_s = (s->end_ms - s->start_ms) / 1000.0;
    double wall_ms = wall1 - wall0;
    long uretilen = 0, tuketilen = 0, oge_sayisi = 0;
    double oge_bekleme = 0, bloke = 0, kilit_bekleme = 0, en_cok = -1;
    int en_cok_idx = 0;
    long ncpu = sysconf(_SC_NPROCESSORS_ONLN);

    for (int i = 0; i < s->nworkers; i++) {
        const worker_stats_t *st = &s->workers[i].st;
        double b = st->wait_full_ms + st->wait_empty_ms + st->lock_wait_ms; // toplam bloke
        if (s->workers[i].role == ROLE_PRODUCER)
            uretilen += st->produced;
        else
            tuketilen += st->consumed;
        oge_bekleme += st->item_wait_ms;
        oge_sayisi += st->item_cnt;
        kilit_bekleme += st->lock_wait_ms;
        bloke += b;
        if (b > en_cok) {
            en_cok = b;
            en_cok_idx = i;
        }
    }
    // hemen Ctrl+C yapılırsa sıfıra bölmeyelim
    if (ncpu < 1)
        ncpu = 1;
    if (sure_s <= 0.0)
        sure_s = 0.001;
    if (wall_ms <= 0.0)
        wall_ms = 1.0;

    printf("\n==================== PERFORMANS OZETI ====================\n");
    printf("Olcum suresi                     : %.2f sn\n", sure_s);
    printf("Ureticilerin urettigi oge        : %ld\n", uretilen);
    printf("Tuketicilerin tukettigi oge      : %ld (aktaricilar dahil)\n", tuketilen);
    // verim = tüketim / süre. Aktarılan öğe her tüketilişinde yeniden sayılıyor
    printf("Verim (throughput)               : %.1f oge/sn\n", tuketilen / sure_s);
    printf("Ortalama ogenin tamponda bekleme : %.2f ms\n", oge_sayisi ? oge_bekleme / oge_sayisi : 0.0);
    printf("Is parcacigi basina bloke sure   : %.1f ms (calisma suresinin %%%.2f'i)\n", bloke / s->nworkers,
           100.0 * bloke / s->nworkers / (sure_s * 1000.0));
    printf("  - bunun kilit (mutex) beklemesi: %.1f ms\n", kilit_bekleme / s->nworkers);
    printf("En cok bloke kalan               : %s (%.1f ms)\n", s->workers[en_cok_idx].id, en_cok);
    printf("Kilitlenme sayisi / sikligi      : %d (dakikada %.2f)\n", s->deadlocks, s->deadlocks / (sure_s / 60.0));
    if (s->deadlocks > 0)
        printf("Ilk kilitlenme tespiti           : %.2f. saniye\n", s->first_deadlock_ms / 1000.0);
    printf("CPU kullanimi                    : %%%.1f (%ld cekirdegin toplamina gore)\n",
           100.0 * cpu_ms() / wall_ms / ncpu, ncpu);

    // yarım kalan kilit beklemeleri yukarıdaki bloke süresinde var, bu tabloda yok.
    // Burada sadece alınabilen kilitler sayılıyor
    printf("\nKilit istatistikleri (yalnizca tamamlanan kilit almalari):");
    printf("\nTampon  Ekleme  Cikarma  Kilit alma  Cekismeli  Ort.kilit bekleme\n");
    for (int b = 0; b < s->nbufs; b++) {
        const buffer_t *bf = &s->bufs[b];
        printf("%-6s %7ld %8ld %11ld %10ld %14.3f ms\n", bf->name, bf->total_put, bf->total_get, bf->lock_acq,
               bf->lock_contended, bf->lock_acq ? bf->lock_wait_ms / bf->lock_acq : 0.0);
    }
    printf("==========================================================\n");
}
