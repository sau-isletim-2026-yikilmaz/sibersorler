/*
 * deadlock.h - Kilitlenme (deadlock) tespit ve izleme modülü
 *
 * Çalışma anında bir Kaynak Tahsis Grafiği (Resource Allocation Graph) tutulur:
 *   - Kaynaklar     : tampon kilitleri (R_A, R_B, ...)
 *   - Atama kenarı  : R -> T  (owner[R] = T, T kilidi tutuyor)
 *   - Talep kenarı  : T -> R  (T, R kilidini bekliyor)
 * İzleme iş parçacığı DETECT_MS'de bir grafiği tarar ve şunları raporlar:
 *   1) Döngüsel bekleme (circular wait) -> KİLİTLENME
 *   2) WARN_MS'den uzun süredir bloke olan iş parçacıkları
 *   3) Kaynak çekişmesi: aynı kilidi bekleyen birden fazla iş parçacığı
 */
#ifndef DEADLOCK_H
#define DEADLOCK_H

struct system;

/* Bir iş parçacığının o anda neyi beklediği */
enum { WK_YOK = 0, WK_KILIT = 1, WK_DOLU = 2, WK_BOS = 3 };

void dl_init(struct system *s);

/* İş parçacıklarının çağırdığı kayıt fonksiyonları (t: iş parçacığı, res: tampon) */
void dl_lock_request(int t, int res);    /* T -> R talep kenarı ekle          */
void dl_lock_acquired(int t, int res);   /* talebi sil, R -> T atama kenarı   */
void dl_lock_cancel(int t);              /* talep geri çekildi (süre doldu)  */
void dl_lock_released(int t, int res);   /* atama kenarını sil               */
void dl_cond_wait_begin(int t, int res, int kind); /* koşul beklemesi: mutex bırakıldı */
void dl_cond_wait_end(int t, int res);   /* koşul beklemesi bitti: mutex geri alındı */

/* İzleme iş parçacığı (arg: system_t*) */
void *dl_monitor_thread(void *arg);

#endif /* DEADLOCK_H */
