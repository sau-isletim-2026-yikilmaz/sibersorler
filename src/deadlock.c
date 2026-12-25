/* deadlock.c - kilitlenme tespiti
 *
 * Kilit sırası: tampon kilidi tutarken graph_mtx alınabilir, tersi yasak.
 * İzleme thread'i tampon kilitlerine hiç dokunmuyor, o yüzden sistem kilitlense de çalışıyor. */
#include "deadlock.h"
#include "common/utils.h"
#include "system.h"

#include <pthread.h>
#include <stdio.h>
#include <string.h>

// kaynak tahsis grafiği, hepsi graph_mtx ile korunuyor
static pthread_mutex_t graph_mtx = PTHREAD_MUTEX_INITIALIZER;
static int owner[MAX_BUFFERS];         // kilit kimde (-1: boş)
static int wait_res[MAX_WORKERS];      // neyi bekliyor (-1: yok)
static int wait_kind[MAX_WORKERS];     // bekleme türü (WK_...)
static double wait_since[MAX_WORKERS]; // ne zamandır bekliyor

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

// buradan next_in_chain'e kadar olanlar grafiği güncelliyor. Thread'ler kilidi isterken,
// alırken, bırakırken ve koşul beklerken çağırıyor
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
    if (owner[res] == t) // cond_wait mutex'i bırakıyor
        owner[res] = -1;
    set_wait(t, res, kind);
    pthread_mutex_unlock(&graph_mtx);
}

void dl_cond_wait_end(int t, int res)
{
    pthread_mutex_lock(&graph_mtx);
    set_wait(t, -1, WK_YOK);
    owner[res] = t; // dönerken mutex geri alındı
    pthread_mutex_unlock(&graph_mtx);
}

// buradan sonrasını sadece izleme thread'i kullanıyor

// t kimi bekliyor: beklediği kaynağın sahibini.
// Dolu/boş bekleyen de mutex'i geri almadan uyanamadığı için o da sahibini bekliyor sayılır
static int next_in_chain(const int *own, const int *kind, const int *res, int t)
{
    if (kind[t] == WK_YOK)
        return -1;
    return own[res[t]];
}

// line sonuna ekler, yer kalmadıysa 0 döner. snprintf sığmayınca yazdığını değil
// yazmak istediğini döndürüyor, kontrol etmezsek len diziyi aşar
static int append(char *line, size_t size, int *len, const char *a, const char *b)
{
    int n = snprintf(line + *len, size - *len, a, b);
    if (n < 0 || n >= (int)size - *len)
        return 0;
    *len += n;
    return 1;
}

// kilitlenmeyi yazdırır: döngü, kilitlerin sahipleri, bloke olan thread'ler
static void report(system_t *s, const int *own, const int *kind, const int *res, const double *since,
                   int start, double now)
{
    char line[512];
    int len = 0, cur = start;

    // döngü: C3 --[R_B]--> C4 --[R_A]--> C3
    do {
        if (!append(line, sizeof(line), &len, "%s", s->workers[cur].id) ||
            !append(line, sizeof(line), &len, " --[%s]--> ", s->bufs[res[cur]].lock_name))
            break;
        cur = own[res[cur]];
    } while (cur != start);
    append(line, sizeof(line), &len, "%s", s->workers[start].id);

    log_yaz(1, "KILITLENME", "!!! KILITLENME TESPIT EDILDI (#%d)", s->deadlocks);
    log_yaz(1, "KILITLENME", "  Dongusel bekleme: %s", line);

    // her kilidin sahibi ve bekleyenleri
    for (int b = 0; b < s->nbufs; b++) {
        len = 0;
        line[0] = '\0';
        for (int t = 0; t < s->nworkers; t++)
            if (kind[t] == WK_KILIT && res[t] == b && !append(line, sizeof(line), &len, " %s", s->workers[t].id))
                break;
        log_yaz(1, "KILITLENME", "  %s: sahibi=%s, bekleyenler:%s", s->bufs[b].lock_name,
                own[b] >= 0 ? s->workers[own[b]].id : "-", len ? line : " -");
    }

    // bloke olan herkes
    for (int t = 0; t < s->nworkers; t++) {
        if (kind[t] == WK_YOK)
            continue;
        log_yaz(1, "KILITLENME", "  %s bloke: %s %s (%.0f ms)", s->workers[t].id,
                kind[t] == WK_KILIT ? s->bufs[res[t]].lock_name : s->bufs[res[t]].name,
                kind[t] == WK_KILIT ? "kilidini bekliyor" : (kind[t] == WK_DOLU ? "dolu, yer bekliyor" : "bos, oge bekliyor"),
                now - since[t]);
    }
}

// DETECT_MS'de bir grafiğe bakar: 1) uzun bloke olanlar 2) çekişme 3) döngü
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

        // grafiği kopyala, gerisini kilidi tutmadan yap
        pthread_mutex_lock(&graph_mtx);
        memcpy(own, owner, sizeof(own));
        memcpy(kind, wait_kind, sizeof(kind));
        memcpy(res, wait_res, sizeof(res));
        memcpy(since, wait_since, sizeof(since));
        pthread_mutex_unlock(&graph_mtx);
        now = now_ms();

        // 1) uzun süredir bloke olanlar (her bekleme için bir kez uyar)
        for (int t = 0; t < s->nworkers; t++) {
            if (kind[t] != WK_YOK && now - since[t] >= WARN_MS && warned[t] != since[t]) {
                warned[t] = since[t];
                log_yaz(1, "UYARI", "Bloke is parcacigi: %s %.0f ms'dir %s %s", s->workers[t].id, now - since[t],
                        kind[t] == WK_KILIT ? s->bufs[res[t]].lock_name : s->bufs[res[t]].name,
                        kind[t] == WK_KILIT ? "kilidini bekliyor" : (kind[t] == WK_DOLU ? "dolu, yer bekliyor" : "bos, oge bekliyor"));
            }
        }

        // 2) aynı kilidi bekleyen 2+ thread varsa çekişme uyarısı (5 sn'de bir)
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

        // 3) döngü ara: her thread en fazla bir şey beklediği için sahip zincirini
        // takip etmek yetiyor. Başladığımız thread'e dönersek kilitlenme var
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
            // aynı kilitlenmeyi her taramada tekrar saymamak için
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
