/* deadlock.h - kilitlenme tespiti
 *
 * Kaynak tahsis grafiği tutuluyor:
 *   R -> T  kilit T'de (atama)
 *   T -> R  T kilidi bekliyor (istek)
 * İzleme thread'i DETECT_MS'de bir bakıp kilitlenme, uzun bloklanma ve çekişme arıyor. */
#ifndef DEADLOCK_H
#define DEADLOCK_H

struct system;

// thread neyi bekliyor: hiçbir şey, kilit, yer açılmasını, öğe gelmesini
enum { WK_YOK = 0, WK_KILIT = 1, WK_DOLU = 2, WK_BOS = 3 };

void dl_init(struct system *s);

// thread'ler durumlarını bunlarla bildiriyor (t: thread, res: tampon)
void dl_lock_request(int t, int res);  // T -> R ekle
void dl_lock_acquired(int t, int res); // isteği sil, R -> T ekle
void dl_lock_cancel(int t);            // vazgeçti (süre doldu)
void dl_lock_released(int t, int res); // R -> T sil
void dl_cond_wait_begin(int t, int res, int kind); // beklemeye girdi, mutex bırakıldı
void dl_cond_wait_end(int t, int res); // bekleme bitti, mutex geri alındı

void *dl_monitor_thread(void *arg); // arg: system_t*

#endif
