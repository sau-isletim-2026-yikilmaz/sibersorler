/*
 * stats.h - Performans metriklerinin hesaplanması ve raporlanması
 *
 * Ölçülen metrikler: verim (throughput), ortalama bekleme süreleri, iş parçacığı
 * bloke süreleri, kilitlenme sıklığı ve (isteğe bağlı) CPU kullanımı.
 */
#ifndef STATS_H
#define STATS_H

#include "system.h"

void stats_cpu_begin(void);           /* CPU ölçüm penceresini aç    */
void stats_cpu_end(void);             /* CPU ölçüm penceresini kapat */
void stats_report(const system_t *s); /* tüm iş parçacıkları bittikten sonra özeti yaz */

#endif /* STATS_H */
