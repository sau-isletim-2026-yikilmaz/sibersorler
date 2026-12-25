/* consumer.h - tüketici
 *
 * Öğeyi alır, süresi kadar bekler. Çıktı tamponu da varsa (B>C3>A) öğeyi oraya yazar. */
#ifndef CONSUMER_H
#define CONSUMER_H

void *consumer_thread(void *arg); // arg: worker_t*

#endif
