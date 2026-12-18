/*
 * consumer.h - Tüketici ve aktarıcı tüketici iş parçacığı
 *
 * Tüketici girdi tamponundan öğe alır (öğe tampondan silinir) ve hesaplamayı
 * simüle etmek için yapılandırılan süre kadar uyur. Tampon boşsa not_empty
 * koşul değişkeninde bekler. Çıktı tamponu da varsa (B>C3>A) öğeyi işleyip
 * çıktı tamponuna ekler (aktarıcı).
 *
 * deadlock:1 modunda aktarıcı, girdi kilidini TUTARKEN çıktı kilidini ister.
 * A>Cx>B önce R_A sonra R_B'yi, B>Cy>A önce R_B sonra R_A'yı alır: kilitler
 * zıt sırada alındığı için döngüsel bekleme (kilitlenme) oluşur (Deney 3).
 */
#ifndef CONSUMER_H
#define CONSUMER_H

void *consumer_thread(void *arg); /* arg: worker_t* */

#endif /* CONSUMER_H */
