# Üretici–Tüketici Sistemi ve Kilitlenme Tespiti

Sakarya Üniversitesi, İşletim Sistemleri 2026–2027 Güz dönem projesi.

Paylaşılan sınırlı tamponlar (bounded buffer) üzerinde eşzamanlı çalışan üretici ve tüketici
iş parçacıklarından oluşan, POSIX thread (pthread) tabanlı bir C uygulaması. Tamponlar mutex
ve koşul değişkenleriyle korunur. Bir izleme iş parçacığı Kaynak Tahsis Grafiği üzerinden
döngüsel beklemeyi (kilitlenme), uzun süre bloke kalan iş parçacıklarını ve kaynak
çekişmesini tespit edip kullanıcıya bildirir.

## Derleme ve çalıştırma

Gereksinimler: Linux (veya WSL), `gcc` ve `make`.

```sh
make                                          # ./prodcons dosyasını üretir
./prodcons configs/ornek.txt                  # tüm olay logları ile (20 sn)
./prodcons configs/deney1_dusuk_yuk.txt -q    # sessiz mod: yalnızca önemli olaylar + özet
./prodcons configs/ornek.txt > cikti.txt      # çıktıyı dosyaya kaydet
sh scripts/run_experiments.sh                 # 5 deneyi çalıştırır -> results/
make clean
```

`-q` (sessiz mod) yalnızca sistem, kilitlenme, uyarı ve özet satırlarını yazar.
`Ctrl+C` ile program düzgün durur ve özet yine yazdırılır.

## Yapılandırma dosyası

```text
A[22]        // A tamponunun kapasitesi
B[12]
t:20         // çalışma süresi (sn)
P1>A         // P1 üreticisi A'ya üretir
A>C1         // C1 tüketicisi A'dan tüketir
B>C3>A       // C3, B'den tüketir ve A'ya üretir (aktarıcı)
P1:2         // P1 her 2 ms'de bir üretir
C1:2         // C1 her tüketimden sonra 2 ms işlem yapar
deadlock:1   // (isteğe bağlı) aktarıcılar girdi kilidini tutarken çıktı kilidini ister
```

- İş parçacığı kimlikleri `P<n>` (üretici) veya `C<n>` (tüketici) biçimindedir.
- Tamponlar, bağlantılarda kullanılmadan önce tanımlanmalıdır.
- Yorumlar `//` veya `#` ile başlar.
- Yapılandırmada en az 3 iş parçacığı bulunmalıdır.
- Süresi verilmeyen iş parçacığı 10 ms kullanır.

## Deneyler (`configs/`)

| Dosya | Senaryo |
|---|---|
| `deney1_dusuk_yuk.txt` | 2 üretici, 2 tüketici (10 ms), A[6] |
| `deney2_yuksek_yuk.txt` | 10 üretici, 10 tüketici (10 ms), A[20] |
| `deney3_kilitlenme.txt` | 4 üretici, 5 tüketici (10 ms), A[5] B[5]; kilitler zıt sırada alınır (`deadlock:1`) |
| `deney4_darbogaz.txt` | 4 üretici (50 ms), 10 tüketici (10 ms), A[5] |
| `deney5_dongusel.txt` | 2 üretici (100 ms), 10 tüketici: A→B, B→A ve A tüketicileri |

Her deney `t:60` ile 60 saniye çalışır.

## Dizin yapısı

```text
Makefile
README.md
configs/            yapılandırma dosyaları (örnek + 5 deney)
scripts/            deneyleri sırayla çalıştıran betik
src/
  main.c            giriş noktası
  config.c/.h       yapılandırma ayrıştırıcısı
  system.c/.h       sistemin kurulması, başlatılması ve durdurulması
  buffer.c/.h       sınırlı tampon: dairesel dizi + mutex + 2 koşul değişkeni
  producer.c/.h     üretici iş parçacığı
  consumer.c/.h     tüketici ve aktarıcı iş parçacığı
  deadlock.c/.h     kilitlenme tespit ve izleme modülü
  stats.c/.h        performans metrikleri
  types.h           ortak veri tipleri
  common/
    utils.c/.h      zaman, uyuma, metin yardımcıları ve loglama
docs/REPORT.pdf     teknik rapor
```
## Grup Üyeleri

| Ad Soyad | Öğrenci No |
|---|---|
| Halil İbrahim Yıkılmaz | B251208018 |
| Ahmet Enes Emre | B251208016 |
| Zeynep Atça | B251208020 |
