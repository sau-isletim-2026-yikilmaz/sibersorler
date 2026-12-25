/* producer.h - üretici: aralığı kadar bekler, 0-999 arası sayı üretip tampona koyar */
#ifndef PRODUCER_H
#define PRODUCER_H

void *producer_thread(void *arg); // arg: worker_t*

#endif
