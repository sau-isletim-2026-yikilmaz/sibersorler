/* stats.h - verim, bekleme, bloke süre, kilitlenme sıklığı ve CPU ölçümü */
#ifndef STATS_H
#define STATS_H

#include "system.h"

void stats_cpu_begin(void); // CPU ölçümünü başlat
void stats_cpu_end(void);   // CPU ölçümünü bitir
void stats_report(const system_t *s); // thread'ler bittikten sonra çağrılmalı

#endif
