/*
 * main.c - Programın giriş noktası
 *
 * Kullanım:  ./prodcons <yapilandirma_dosyasi> [-q]
 *   -q : sessiz mod; yalnızca sistem, kilitlenme, uyarı ve özet satırları yazılır
 *        (60 sn'lik deneylerde terminali boğmamak için)
 * Çıktıyı dosyaya kaydetmek için:  ./prodcons configs/ornek.txt > cikti.txt
 *
 * Akış: yapılandırmayı oku -> sistemi kur -> iş parçacıklarını başlat ->
 *       t saniye bekle -> durdur -> performans özetini yaz
 */
#include "common/utils.h"
#include "config.h"
#include "stats.h"
#include "system.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static volatile sig_atomic_t g_interrupted = 0; /* Ctrl+C ile erken durdurma */
static system_t g_system;                       /* büyük yapı: statik bellekte */

static void on_sigint(int sig)
{
    (void)sig;
    g_interrupted = 1;
}

int main(int argc, char **argv)
{
    config_t cfg;
    char err[256];
    int sessiz = (argc > 2 && strcmp(argv[2], "-q") == 0);
    double deadline;

    if (argc < 2) {
        fprintf(stderr, "Kullanim: %s <yapilandirma_dosyasi> [-q]\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (config_load(argv[1], &cfg, err, sizeof(err)) != 0) {
        fprintf(stderr, "Yapilandirma hatasi: %s\n", err);
        return EXIT_FAILURE;
    }
    config_print(&cfg);

    signal(SIGINT, on_sigint); /* Ctrl+C: program kesilmeden düzgün durup özet yazar */
    log_baslat(sessiz);

    if (system_init(&g_system, &cfg) != 0)
        return EXIT_FAILURE;
    stats_cpu_begin();
    if (system_start(&g_system) != 0) {
        system_stop(&g_system);
        system_destroy(&g_system);
        return EXIT_FAILURE;
    }

    /* Çalışma süresi (t) dolana veya Ctrl+C basılana kadar bekle */
    deadline = g_system.start_ms + cfg.duration_s * 1000.0;
    while (now_ms() < deadline && !g_interrupted)
        sleep_ms(50);

    stats_cpu_end();
    system_stop(&g_system);
    stats_report(&g_system);
    system_destroy(&g_system);
    return EXIT_SUCCESS;
}
