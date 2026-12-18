/*
 * producer.h - Üretici iş parçacığı
 *
 * Yapılandırmadaki aralık kadar uyur, 0..999 arası bir tamsayı üretir ve çıktı
 * tamponuna ekler. Tampon doluysa not_full koşul değişkeninde bekler.
 */
#ifndef PRODUCER_H
#define PRODUCER_H

void *producer_thread(void *arg); /* arg: worker_t* */

#endif /* PRODUCER_H */
