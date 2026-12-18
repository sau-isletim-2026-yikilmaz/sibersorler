/*
 * config.c - Yapılandırma dosyası ayrıştırıcısının gerçekleştirimi
 *
 * Dosya satır satır okunur. Her satırdaki ayırıcı karaktere göre türü belirlenir:
 *   '[' -> tampon tanımı, '>' -> bağlantı, ':' -> anahtar:değer
 * Tamponlar, bağlantılarda kullanılmadan önce (dosyanın başında) tanımlanmalıdır.
 */
#include "config.h"
#include "common/utils.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* P<sayı> veya C<sayı> biçiminde mi? */
static int is_worker_id(const char *s)
{
    if ((s[0] != 'P' && s[0] != 'C') || !isdigit((unsigned char)s[1]))
        return 0;
    for (s++; *s; s++)
        if (!isdigit((unsigned char)*s))
            return 0;
    return 1;
}

static int find_buffer(const config_t *cfg, const char *name)
{
    for (int i = 0; i < cfg->nbufs; i++)
        if (strcmp(cfg->bufs[i].name, name) == 0)
            return i;
    return -1;
}

/* İş parçacığını bulur, yoksa yeni kayıt açar (kapasite dolarsa -1) */
static int get_worker(config_t *cfg, const char *id)
{
    worker_cfg_t *w;

    for (int i = 0; i < cfg->nworkers; i++)
        if (strcmp(cfg->workers[i].id, id) == 0)
            return i;
    if (cfg->nworkers >= MAX_WORKERS)
        return -1;

    w = &cfg->workers[cfg->nworkers];
    snprintf(w->id, NAME_LEN, "%s", id);
    w->role = (id[0] == 'P') ? ROLE_PRODUCER : ROLE_CONSUMER;
    w->in_buf = -1;
    w->out_buf = -1;
    w->period_ms = DEFAULT_PERIOD_MS;
    return cfg->nworkers++;
}

/* Bağlantı satırı: "P1>A", "A>C1" veya "B>C3>A" */
static int parse_link(config_t *cfg, char *s)
{
    char *p1 = s, *p2, *p3 = NULL, *gt;
    int w;

    gt = strchr(p1, '>');
    *gt = '\0';
    p2 = gt + 1;
    if ((gt = strchr(p2, '>')) != NULL) {
        *gt = '\0';
        p3 = str_trim(gt + 1);
    }
    p1 = str_trim(p1);
    p2 = str_trim(p2);

    if (p3 != NULL) {                        /* B>C3>A : aktarıcı tüketici */
        if (!is_worker_id(p2) || p2[0] != 'C' || (w = get_worker(cfg, p2)) < 0)
            return -1;
        cfg->workers[w].in_buf = find_buffer(cfg, p1);
        cfg->workers[w].out_buf = find_buffer(cfg, p3);
        return (cfg->workers[w].in_buf < 0 || cfg->workers[w].out_buf < 0) ? -1 : 0;
    }
    if (is_worker_id(p1)) {                  /* P1>A : üretim */
        if ((w = get_worker(cfg, p1)) < 0)
            return -1;
        cfg->workers[w].out_buf = find_buffer(cfg, p2);
        return cfg->workers[w].out_buf < 0 ? -1 : 0;
    }
    if (is_worker_id(p2) && p2[0] == 'C') {  /* A>C1 : tüketim */
        if ((w = get_worker(cfg, p2)) < 0)
            return -1;
        cfg->workers[w].in_buf = find_buffer(cfg, p1);
        return cfg->workers[w].in_buf < 0 ? -1 : 0;
    }
    return -1;
}

int config_load(const char *path, config_t *cfg, char *err, size_t errlen)
{
    char line[256], orig[256], *s, *c;
    int lineno = 0, ok;
    FILE *fp = fopen(path, "r");

    memset(cfg, 0, sizeof(*cfg));
    cfg->duration_s = 20; /* t verilmezse varsayılan */
    if (fp == NULL) {
        snprintf(err, errlen, "Dosya acilamadi: %s", path);
        return -1;
    }

    while (fgets(line, sizeof(line), fp) != NULL) {
        lineno++;
        if ((c = strstr(line, "//")) != NULL) /* yorumları kes */
            *c = '\0';
        if ((c = strchr(line, '#')) != NULL)
            *c = '\0';
        s = str_trim(line);
        if (*s == '\0')
            continue;
        snprintf(orig, sizeof(orig), "%s", s); /* hata mesajı için ayrıştırılmamış hali */

        if (strchr(s, '[')) {
            /* Tampon tanımı: A[22] */
            char name[NAME_LEN];
            int cap;
            char *rb = strchr(s, ']');
            /* ']' olmalı ve ondan sonra bir şey gelmemeli: "A[10" ve "A[10]abc" reddedilir */
            ok = rb != NULL && *str_trim(rb + 1) == '\0' && sscanf(s, "%15[^[][%d]", name, &cap) == 2 &&
                 cap > 0 && cfg->nbufs < MAX_BUFFERS;
            if (ok) {
                snprintf(cfg->bufs[cfg->nbufs].name, NAME_LEN, "%s", str_trim(name));
                ok = find_buffer(cfg, cfg->bufs[cfg->nbufs].name) < 0; /* tekrar tanım yok */
                cfg->bufs[cfg->nbufs].capacity = cap;
                if (ok)
                    cfg->nbufs++;
            }
        } else if (strchr(s, '>')) {
            ok = parse_link(cfg, s) == 0;
        } else if ((c = strchr(s, ':')) != NULL) {
            /* Anahtar:değer -> t:60, deadlock:1, P1:10 */
            char *key, *val;
            int v;
            *c = '\0';
            key = str_trim(s);
            val = str_trim(c + 1);
            v = atoi(val);
            if (strcmp(key, "t") == 0) {
                cfg->duration_s = v;
                ok = v > 0;
            } else if (strcmp(key, "deadlock") == 0) {
                cfg->atomic_transfer = (v != 0);
                ok = 1;
            } else if (is_worker_id(key)) {
                int w = get_worker(cfg, key);
                ok = w >= 0 && v > 0;
                if (ok)
                    cfg->workers[w].period_ms = v;
            } else {
                ok = 0;
            }
        } else {
            ok = 0;
        }

        if (!ok) {
            snprintf(err, errlen, "Satir %d gecersiz (tanimsiz tampon veya hatali bicim): %s", lineno, orig);
            fclose(fp);
            return -1;
        }
    }
    fclose(fp);

    /* ---------------- Doğrulama ---------------- */
    if (cfg->nbufs == 0) {
        snprintf(err, errlen, "En az bir tampon tanimlanmali (ornek: A[10])");
        return -1;
    }
    if (cfg->nworkers < MIN_WORKERS) {
        snprintf(err, errlen, "En az %d is parcacigi olmali (bulunan: %d)", MIN_WORKERS, cfg->nworkers);
        return -1;
    }
    for (int i = 0; i < cfg->nworkers; i++) {
        const worker_cfg_t *w = &cfg->workers[i];
        if (w->role == ROLE_PRODUCER && (w->out_buf < 0 || w->in_buf >= 0)) {
            snprintf(err, errlen, "%s ureticisinin yalnizca cikti tamponu olmali (ornek: %s>A)", w->id, w->id);
            return -1;
        }
        if (w->role == ROLE_CONSUMER && w->in_buf < 0) {
            snprintf(err, errlen, "%s tuketicisinin girdi tamponu yok (ornek: A>%s)", w->id, w->id);
            return -1;
        }
        if (w->in_buf >= 0 && w->in_buf == w->out_buf) {
            snprintf(err, errlen, "%s ayni tampondan tuketip ayni tampona uretemez", w->id);
            return -1;
        }
    }
    return 0;
}

void config_print(const config_t *cfg)
{
    printf("\n============ YAPILANDIRMA ============\n");
    printf("Calisma suresi : %d sn\n", cfg->duration_s);
    printf("Kilit modu     : %s\n", cfg->atomic_transfer
                                        ? "deadlock:1 (aktarici girdi kilidini tutarken cikti kilidini ister)"
                                        : "normal (kilitler ayri ayri alinir)");
    printf("Tamponlar      :");
    for (int i = 0; i < cfg->nbufs; i++)
        printf(" %s[%d]", cfg->bufs[i].name, cfg->bufs[i].capacity);
    printf("\n\n%-5s %-9s %-6s %-6s %s\n", "ID", "Rol", "Girdi", "Cikti", "Aralik");
    for (int i = 0; i < cfg->nworkers; i++) {
        const worker_cfg_t *w = &cfg->workers[i];
        printf("%-5s %-9s %-6s %-6s %ld ms\n", w->id,
               w->role == ROLE_PRODUCER ? "uretici" : (w->out_buf >= 0 ? "aktarici" : "tuketici"),
               w->in_buf >= 0 ? cfg->bufs[w->in_buf].name : "-",
               w->out_buf >= 0 ? cfg->bufs[w->out_buf].name : "-", w->period_ms);
    }
    printf("======================================\n\n");
}
