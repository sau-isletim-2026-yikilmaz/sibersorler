/*
 * deadlock.c - Kilitlenme tespit ve izleme modülünün gerçekleştirimi
 *
 * Kilit sırası kuralı: graph_mtx, tampon kilidi tutulurken alınabilir; ancak
 * graph_mtx tutulurken hiçbir tampon kilidi istenmez. İzleme iş parçacığı tampon
 * kilitlerini hiç almaz; bu yüzden sistem kilitlense bile çalışmaya devam eder.
 */
#include "deadlock.h"
#include "common/utils.h"
#include "system.h"

#include <pthread.h>
#include <stdio.h>
#include <string.h>

/* ---------------- Kaynak Tahsis Grafiği (graph_mtx ile korunur) ---------------- */
static pthread_mutex_t graph_mtx = PTHREAD_MUTEX_INITIALIZER;
static int owner[MAX_BUFFERS];          /* kaynağı tutan iş parçacığı (-1: boş) */
static int wait_res[MAX_WORKERS];       /* beklenen tampon / kilit (-1: yok)    */
static int wait_kind[MAX_WORKERS];      /* WK_YOK, WK_KILIT, WK_DOLU, WK_BOS     */
static double wait_since[MAX_WORKERS];  /* beklemenin başladığı an (ms)          */

void dl_init(system_t *s)
{
    (void)s;
    for (int i = 0; i < MAX_BUFFERS; i++)
        owner[i] = -1;
    for (int i = 0; i < MAX_WORKERS; i++) {
        wait_res[i] = -1;
        wait_kind[i] = WK_YOK;
    }
}

/* Bekleme kaydını günceller (tüm kayıt fonksiyonlarının ortak kısmı) */
static void set_wait(int t, int res, int kind)
{
    wait_res[t] = res;
    wait_kind[t] = kind;
    wait_since[t] = now_ms();
}

void dl_lock_request(int t, int res)
{
    pthread_mutex_lock(&graph_mtx);
    set_wait(t, res, WK_KILIT);
    pthread_mutex_unlock(&graph_mtx);
}

void dl_lock_acquired(int t, int res)
{
    pthread_mutex_lock(&graph_mtx);
    set_wait(t, -1, WK_YOK);
    owner[res] = t;
    pthread_mutex_unlock(&graph_mtx);
}

void dl_lock_cancel(int t)
{
    pthread_mutex_lock(&graph_mtx);
    set_wait(t, -1, WK_YOK);
    pthread_mutex_unlock(&graph_mtx);
}

void dl_lock_released(int t, int res)
{
    pthread_mutex_lock(&graph_mtx);
    if (owner[res] == t)
        owner[res] = -1;
    pthread_mutex_unlock(&graph_mtx);
}

void dl_cond_wait_begin(int t, int res, int kind)
{
    pthread_mutex_lock(&graph_mtx);
    if (owner[res] == t) /* pthread_cond_wait mutex'i bırakır */
        owner[res] = -1;
    set_wait(t, res, kind);
    pthread_mutex_unlock(&graph_mtx);
}

void dl_cond_wait_end(int t, int res)
{
    pthread_mutex_lock(&graph_mtx);
    set_wait(t, -1, WK_YOK);
    owner[res] = t; /* pthread_cond_wait dönerken mutex'i yeniden almıştır */
    pthread_mutex_unlock(&graph_mtx);
}

/* ---------------- Analiz (yalnızca izleme iş parçacığı) ---------------- */

/* Bekleme grafiğinde t'nin beklediği iş parçacığı: beklediği kaynağın sahibi.
 * Koşul (dolu/boş) bekleyen biri de mutex başkasındaysa uyanamaz; pthread_cond_wait
 * mutex'i geri almadan dönemeyeceği için o da mutex'in sahibini bekler. */
static int next_in_chain(const int *own, const int *kind, const int *res, int t)
{
    if (kind[t] == WK_YOK)
        return -1;
    return own[res[t]];
}

/* line dizisinin sonuna güvenli ekleme. snprintf, yer yetmezse yazdığını değil
 * yazmak istediğini döndürür; bu durumda len sınırı aşmasın diye ekleme yapılmaz.
 * Dönüş: 1 eklendi, 0 yer kalmadı. */
static int append(char *line, size_t size, int *len, const char *a, const char *b)
{
    int n = snprintf(line + *len, size - *len, a, b);
    if (n < 0 || n >= (int)size - *len)
        return 0;
    *len += n;
    return 1;
}

/* Döngüyü ve kaynak durumunu kullanıcıya raporlar */
static void report(system_t *s, const int *own, const int *kind, const int *res, const double *since,
                   int start, double now)
{
    char line[512];
    int len = 0, cur = start;

    /* 1) Döngüsel bekleme zinciri: C3 --[R_B]--> C4 --[R_A]--> C3 */
    do {
        if (!append(line, sizeof(line), &len, "%s", s->workers[cur].id) ||
            !append(line, sizeof(line), &len, " --[%s]--> ", s->bufs[res[cur]].lock_name))
            break;
        cur = own[res[cur]];
    } while (cur != start);
    append(line, sizeof(line), &len, "%s", s->workers[start].id);

    log_yaz(1, "KILITLENME", "!!! KILITLENME TESPIT EDILDI (#%d)", s->deadlocks);
    log_yaz(1, "KILITLENME", "  Dongusel bekleme: %s", line);

    /* 2) Kaynak tahsis grafiği: her kilidin sahibi ve bekleyenleri */
    for (int b = 0; b < s->nbufs; b++) {
        len = 0;
        line[0] = '\0';
        for (int t = 0; t < s->nworkers; t++)
            if (kind[t] == WK_KILIT && res[t] == b && !append(line, sizeof(line), &len, " %s", s->workers[t].id))
                break;
        log_yaz(1, "KILITLENME", "  %s: sahibi=%s, bekleyenler:%s", s->bufs[b].lock_name,
                own[b] >= 0 ? s->workers[own[b]].id : "-", len ? line : " -");
    }

    /* 3) Bloke olan tüm iş parçacıkları */
    for (int t = 0; t < s->nworkers; t++) {
        if (kind[t] == WK_YOK)
            continue;
        log_yaz(1, "KILITLENME", "  %s bloke: %s %s (%.0f ms)", s->workers[t].id,
                kind[t] == WK_KILIT ? s->bufs[res[t]].lock_name : s->bufs[res[t]].name,
                kind[t] == WK_KILIT ? "kilidini bekliyor" : (kind[t] == WK_DOLU ? "dolu, yer bekliyor" : "bos, oge bekliyor"),
                now - since[t]);
    }
}

void *dl_monitor_thread(void *arg)
{
    system_t *s = (system_t *)arg;
    int own[MAX_BUFFERS], kind[MAX_WORKERS], res[MAX_WORKERS];
    double since[MAX_WORKERS], warned[MAX_WORKERS] = {0}, contention_warn[MAX_BUFFERS] = {0};
    int aktif_kilitlenme = 0;

    log_yaz(1, "SISTEM", "Kilitlenme dedektoru basladi (tarama araligi %d ms)", DETECT_MS);

    while (s->running) {
        double now;
        int found = -1;

        sleep_ms(DETECT_MS);
        if (!s->running)
            break;

        /* Grafiğin tutarlı bir kopyasını al; analiz kilit dışında yapılır */
        pthread_mutex_lock(&graph_mtx);
        memcpy(own, owner, sizeof(own));
        memcpy(kind, wait_kind, sizeof(kind));
        memcpy(res, wait_res, sizeof(res));
        memcpy(since, wait_since, sizeof(since));
        pthread_mutex_unlock(&graph_mtx);
        now = now_ms();

        /* --- 1) Uzun süre bloke kalan iş parçacıkları (her bekleme için bir kez) --- */
        for (int t = 0; t < s->nworkers; t++) {
            if (kind[t] != WK_YOK && now - since[t] >= WARN_MS && warned[t] != since[t]) {
                warned[t] = since[t];
                log_yaz(1, "UYARI", "Bloke is parcacigi: %s %.0f ms'dir %s %s", s->workers[t].id, now - since[t],
                        kind[t] == WK_KILIT ? s->bufs[res[t]].lock_name : s->bufs[res[t]].name,
                        kind[t] == WK_KILIT ? "kilidini bekliyor" : (kind[t] == WK_DOLU ? "dolu, yer bekliyor" : "bos, oge bekliyor"));
            }
        }

        /* --- 2) Kaynak çekişmesi: aynı kilidi bekleyen 2+ iş parçacığı (5 sn'de bir) --- */
        for (int b = 0; b < s->nbufs; b++) {
            int n = 0;
            for (int t = 0; t < s->nworkers; t++)
                n += (kind[t] == WK_KILIT && res[t] == b);
            if (n >= 2 && now - contention_warn[b] >= 5000) {
                contention_warn[b] = now;
                log_yaz(1, "UYARI", "Kaynak cekismesi: %s kilidini %d is parcacigi bekliyor (sahibi %s)",
                        s->bufs[b].lock_name, n, own[b] >= 0 ? s->workers[own[b]].id : "-");
            }
        }

        /* --- 3) Döngüsel bekleme: her iş parçacığı en fazla bir şey beklediği için
         *        "bekledigi kaynagin sahibi" zincirini izlemek yeterli. Zincir başladığı
         *        iş parçacığına geri dönerse döngü (kilitlenme) vardır. --- */
        for (int t = 0; t < s->nworkers && found < 0; t++) {
            int visited[MAX_WORKERS] = {0};
            int cur = t;
            if (kind[t] == WK_YOK)
                continue;
            while (cur >= 0 && !visited[cur]) {
                visited[cur] = 1;
                cur = next_in_chain(own, kind, res, cur);
            }
            if (cur == t)
                found = t;
        }

        if (found >= 0 && !aktif_kilitlenme) {
            /* Yeni kilitlenme: aynı kilitlenmeyi her taramada tekrar saymamak için bayrak */
            aktif_kilitlenme = 1;
            s->deadlocks++;
            if (s->first_deadlock_ms == 0)
                s->first_deadlock_ms = now - s->start_ms;
            report(s, own, kind, res, since, found, now);
        } else if (found < 0) {
            aktif_kilitlenme = 0;
        }
    }
    return NULL;
}
