/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 A. Akif T.
 * Küçük HTTP/1.1 sunucusu (her istek bir bağlantı). Yalnız verilen yerel adreslere bağlanır. */
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include "core.h"

#define MAX_ADRES 16
#define MAX_BAGLANTI 32
#define MAX_BASLIK 4096
#define MAX_GOVDE 160000 /* boşluklu yazılmış 160x160 JSON sığmalı */
#define NGUNLUK 200

static pthread_rwlock_t mk = PTHREAD_RWLOCK_INITIALIZER; /* modeller */
static Model *modeller[MAX_MODEL];
static pthread_mutex_t ak = PTHREAD_MUTEX_INITIALIZER;   /* ayar, adres, günlük, sayaç */
static int vulkan_sun, aktif, calisiyor, port_no, borular[2] = {-1, -1};
static char anahtar[128], adresler[1024], bagli[1024], *sayfa;
static size_t sayfa_n;
static pthread_t dinleyici;
static char gunluk[NGUNLUK][320];
static unsigned long toplam;

static uint64_t simdi_us(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000;
}

/* ---------- model kaydı ---------- */
static int model_bul(const char *id) {
    for (int i = 0; i < MAX_MODEL; i++)
        if (modeller[i] && !strcmp(modeller[i]->id, id)) return i;
    return -1;
}

int sunucu_model_ekle(const char *yol, const char *id, int etkin, char *err, size_t errn) {
    for (const char *p = id; *p; p++)
        if (!(*p == '_' || *p == '-' || *p == '.' || (*p >= '0' && *p <= '9') || ((*p | 32) >= 'a' && (*p | 32) <= 'z'))) {
            snprintf(err, errn, "dosya adında yalnız harf, rakam, . _ - olabilir");
            return -1;
        }
    if (!*id || strlen(id) > 63) { snprintf(err, errn, "dosya adı boş ya da çok uzun"); return -1; }
    Model *m = model_yukle(yol, id, err, errn);
    if (!m) return -1;
    m->etkin = etkin;
    pthread_rwlock_wrlock(&mk);
    int i = model_bul(id);
    if (i < 0)
        for (i = 0; i < MAX_MODEL && modeller[i]; i++) {}
    if (i == MAX_MODEL) {
        pthread_rwlock_unlock(&mk);
        model_sil(m);
        snprintf(err, errn, "model sayısı sınırı (%d)", MAX_MODEL);
        return -1;
    }
    Model *eski = modeller[i];
    modeller[i] = m;
    pthread_rwlock_unlock(&mk);
    model_sil(eski);
    return 0;
}

void sunucu_model_sil(const char *id) {
    pthread_rwlock_wrlock(&mk);
    int i = model_bul(id);
    Model *eski = i >= 0 ? modeller[i] : NULL;
    if (i >= 0) modeller[i] = NULL;
    pthread_rwlock_unlock(&mk);
    model_sil(eski);
}

void sunucu_model_etkin(const char *id, int etkin) {
    /* okuma kilidi yeter: süren uzun bir çıkarım arayüzü bekletmesin */
    pthread_rwlock_rdlock(&mk);
    int i = model_bul(id);
    if (i >= 0) __atomic_store_n(&modeller[i]->etkin, etkin, __ATOMIC_RELAXED);
    pthread_rwlock_unlock(&mk);
}

/* satır: id \t etkin \t ad \t bayt */
void sunucu_model_listesi(char *c, size_t n) {
    size_t u = 0;
    c[0] = 0;
    pthread_rwlock_rdlock(&mk);
    for (int i = 0; i < MAX_MODEL; i++)
        if (modeller[i] && u + 200 < n)
            u += snprintf(c + u, n - u, "%s\t%d\t%s\t%zu\n", modeller[i]->id, modeller[i]->etkin, modeller[i]->ad,
                          modeller[i]->bayt);
    pthread_rwlock_unlock(&mk);
}

void sunucu_ayar(int vs, const char *a) {
    pthread_mutex_lock(&ak);
    vulkan_sun = vs;
    snprintf(anahtar, sizeof anahtar, "%s", a ? a : "");
    pthread_mutex_unlock(&ak);
}

void sunucu_sayfa(const char *h, size_t n) {
    pthread_mutex_lock(&ak);
    if (!sayfa && (sayfa = malloc(n))) { memcpy(sayfa, h, n); sayfa_n = n; }
    pthread_mutex_unlock(&ak);
}

static void gunlukle(const char *ip, const char *yol, int kod, const char *ayrinti, uint64_t us) {
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    pthread_mutex_lock(&ak);
    snprintf(gunluk[toplam % NGUNLUK], sizeof gunluk[0], "%02d:%02d:%02d %s %s %d %s %llu us", tm.tm_hour, tm.tm_min,
             tm.tm_sec, ip, yol, kod, ayrinti, (unsigned long long)us);
    toplam++;
    pthread_mutex_unlock(&ak);
}

/* en yeni üstte */
void sunucu_gunluk(char *c, size_t n) {
    size_t u = 0;
    c[0] = 0;
    pthread_mutex_lock(&ak);
    u += snprintf(c, n, "Toplam istek: %lu\n", toplam);
    for (unsigned long i = 0; i < NGUNLUK && i < toplam && u + 330 < n; i++)
        u += snprintf(c + u, n - u, "%s\n", gunluk[(toplam - 1 - i) % NGUNLUK]);
    pthread_mutex_unlock(&ak);
}

void sunucu_durum(char *c, size_t n) {
    pthread_mutex_lock(&ak);
    snprintf(c, n, "%s", calisiyor ? bagli : "");
    pthread_mutex_unlock(&ak);
}

/* Uygulamanın kendi çizim ekranı için: ağ kullanmadan sınıflandırır.
 * Başarılı: "rakam\tsüre_us\tlogits|votes\ts0,...,s9"; hata: "!ileti". */
void sunucu_yerel(const char *id, const uint8_t *g28, int on, int gpu, char *c, size_t n) {
    uint8_t h[784];
    Sonuc s;
    memset(&s, 0, sizeof s);
    int on_kod = 0;
    if (on) {
        void *ram = malloc(RAKAM_ON_RAM(28, 28));
        if (!ram) { snprintf(c, n, "!Bellek yetersiz."); return; }
        on_kod = rakam_on(g28, 28, 28, 28, h, ram, NULL);
        free(ram);
    } else
        memcpy(h, g28, 784);
    pthread_rwlock_rdlock(&mk);
    int i = model_bul(id);
    Model *m = i >= 0 ? modeller[i] : NULL;
    if (!m || (gpu && !(vk_hazir() && vk_uygun(m)))) {
        pthread_rwlock_unlock(&mk);
        snprintf(c, n, m ? "!Bu model bu aygıtta Vulkan ile çalışmıyor." : "!Model bulunamadı.");
        return;
    }
    uint64_t t1 = simdi_us();
    int r = 0;
    if (on_kod) s.rakam = on_kod;
    else r = gpu ? vk_calistir(m, h, &s) : motor_cpu(m, h, &s);
    uint64_t t2 = simdi_us();
    int oylu = m->tur != T_AG && !(m->tur == T_SON && m->son.alt == SON_SOFTMAX);
    pthread_rwlock_unlock(&mk);
    if (r) { snprintf(c, n, "!Çıkarım başarısız."); return; }
    size_t u = snprintf(c, n, "%d\t%llu\t%s\t", s.rakam, (unsigned long long)(t2 - t1), oylu ? "votes" : "logits");
    for (int k = 0; k < 10 && u < n; k++) u += snprintf(c + u, n - u, "%s%d", k ? "," : "", (int)s.skor[k]);
}

/* ---------- HTTP ---------- */
static void gonder(int fd, const void *p, size_t n) {
    const char *b = p;
    while (n) {
        ssize_t r = send(fd, b, n, MSG_NOSIGNAL);
        if (r <= 0) return;
        b += r;
        n -= (size_t)r;
    }
}

static void yanit(int fd, int kod, const char *tur, const void *g, size_t n) {
    const char *m = kod == 200 ? "OK" : kod == 400 ? "Bad Request" : kod == 401 ? "Unauthorized" :
                    kod == 403 ? "Forbidden" : kod == 404 ? "Not Found" : kod == 405 ? "Method Not Allowed" :
                    kod == 413 ? "Payload Too Large" : kod == 503 ? "Service Unavailable" : "Error";
    char b[300];
    int u = snprintf(b, sizeof b,
                     "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nConnection: close\r\n"
                     "Cache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\n\r\n", kod, m, tur, n);
    gonder(fd, b, (size_t)u);
    gonder(fd, g, n);
}

static void hata_yaniti(int fd, int kod, const char *ne) {
    char b[200];
    int n = snprintf(b, sizeof b, "{\"error\":\"%s\"}\n", ne);
    yanit(fd, kod, "application/json", b, (size_t)n);
}

/* "?a=b&c=d" içinden değer */
static int sorgu(const char *q, const char *ad, char *c, size_t n) {
    size_t l = strlen(ad);
    while (q && *q) {
        if (!strncmp(q, ad, l) && q[l] == '=') {
            size_t i = 0;
            for (q += l + 1; *q && *q != '&' && i + 1 < n; q++) c[i++] = *q;
            c[i] = 0;
            return 1;
        }
        q = strchr(q, '&');
        if (q) q++;
    }
    c[0] = 0;
    return 0;
}

/* {"pixels":[...]} ya da düz [..]: tam n tane 0-255 */
static int json_pikseller(const char *s, uint8_t *c, int n) {
    const char *p = strchr(s, '[');
    if (!p) return -1;
    p++;
    for (int i = 0; i < n; i++) {
        char *e;
        long v = strtol(p, &e, 10);
        if (e == p || v < 0 || v > 255) return -1;
        c[i] = (uint8_t)v;
        p = e;
        while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t') p++;
        if (*p != (i + 1 < n ? ',' : ']')) return -1;
        p++;
    }
    return 0;
}

static void modeller_json(int fd) {
    char b[MAX_MODEL * 250 + 300];
    pthread_mutex_lock(&ak);
    int vs = vulkan_sun;
    pthread_mutex_unlock(&ak);
    int vk = vs && vk_hazir();
    size_t u = snprintf(b, sizeof b, "{\"vulkan\":%s,\"models\":[", vk ? "true" : "false");
    pthread_rwlock_rdlock(&mk);
    for (int i = 0, ilk = 1; i < MAX_MODEL; i++) {
        Model *m = modeller[i];
        if (!m || !__atomic_load_n(&m->etkin, __ATOMIC_RELAXED)) continue;
        char ad[64];
        snprintf(ad, sizeof ad, "%s", m->ad);
        for (char *p = ad; *p; p++)
            if (*p == '"' || *p == '\\' || (unsigned char)*p < 32) *p = '_';
        u += snprintf(b + u, sizeof b - u, "%s{\"id\":\"%s\",\"type\":\"%s\",\"name\":\"%s\",\"bytes\":%zu,\"vulkan\":%s}",
                      ilk ? "" : ",", m->id, m->tur == T_AG || (m->tur == T_SON && m->son.alt == SON_SOFTMAX) ? "nn"
                      : m->tur == T_ORMAN || (m->tur == T_SON && m->son.alt == SON_ORMAN) ? "forest" : "svm", ad, m->bayt,
                      vk_uygun(m) ? "true" : "false");
        ilk = 0;
    }
    pthread_rwlock_unlock(&mk);
    u += snprintf(b + u, sizeof b - u, "]}\n");
    yanit(fd, 200, "application/json", b, u);
}

static int siniflandir(int fd, const char *q, const char *tur, const uint8_t *govde, size_t n, char *ayr, size_t an) {
#define RED(k, ne) do { snprintf(ayr, an, "%s", ne); hata_yaniti(fd, k, ne); return k; } while (0)
    char id[64], arka[16], v[16];
    uint64_t t0 = simdi_us();
    int w = 28, h = 28, on = 0, metin = 0;
    if (!sorgu(q, "model", id, sizeof id)) RED(400, "model parameter required");
    sorgu(q, "backend", arka, sizeof arka);
    if (*arka && strcmp(arka, "cpu") && strcmp(arka, "vulkan")) RED(400, "backend must be cpu or vulkan");
    int gpu = !strcmp(arka, "vulkan");
    if (sorgu(q, "preprocess", v, sizeof v)) on = !strcmp(v, "1");
    if (sorgu(q, "w", v, sizeof v)) w = atoi(v);
    if (sorgu(q, "h", v, sizeof v)) h = atoi(v);
    if (sorgu(q, "format", v, sizeof v)) metin = !strcmp(v, "text");
    if (w < 12 || h < 12 || w > 160 || h > 160) RED(400, "w and h must be 12..160");
    if ((w != 28 || h != 28) && !on) RED(400, "sizes other than 28x28 need preprocess=1");
    pthread_mutex_lock(&ak);
    int vs = vulkan_sun;
    pthread_mutex_unlock(&ak);
    if (gpu && !vs) RED(403, "vulkan is disabled on this server");
    if (gpu && !vk_hazir()) RED(503, "vulkan is not available on this device");

    uint8_t *g = malloc((size_t)w * h);
    if (!g) RED(503, "out of memory");
    if (strstr(tur, "json")) {
        if (json_pikseller((const char *)govde, g, w * h)) { free(g); RED(400, "pixels must be w*h integers 0..255"); }
    } else {
        if (n != (size_t)w * h) { free(g); RED(400, "body must be exactly w*h bytes"); }
        memcpy(g, govde, n);
    }
    uint8_t g28[784];
    Sonuc s;
    memset(&s, 0, sizeof s);
    int on_kod = 0;
    if (on) {
        void *ram = malloc(RAKAM_ON_RAM(w, h));
        if (!ram) { free(g); RED(503, "out of memory"); }
        on_kod = rakam_on(g, w, h, w, g28, ram, NULL);
        free(ram);
    } else
        memcpy(g28, g, 784);
    free(g);

    pthread_rwlock_rdlock(&mk);
    int i = model_bul(id);
    Model *m = i >= 0 ? modeller[i] : NULL;
    if (!m || !__atomic_load_n(&m->etkin, __ATOMIC_RELAXED)) {
        pthread_rwlock_unlock(&mk);
        if (!m) RED(404, "unknown model");
        RED(403, "model is disabled on this server");
    }
    if (gpu && !vk_uygun(m)) {
        pthread_rwlock_unlock(&mk);
        RED(400, "this model has no vulkan path, use backend=cpu");
    }
    uint64_t t1 = simdi_us();
    int r = 0;
    if (on_kod) s.rakam = on_kod; /* boş ya da karmaşık: model çalıştırılmaz */
    else r = gpu ? vk_calistir(m, g28, &s) : motor_cpu(m, g28, &s);
    uint64_t t2 = simdi_us();
    int oylu = m->tur != T_AG && !(m->tur == T_SON && m->son.alt == SON_SOFTMAX);
    pthread_rwlock_unlock(&mk);
    if (r) RED(503, gpu ? "vulkan inference failed" : "inference failed");

    const char *be = gpu ? "vulkan" : "cpu";
    snprintf(ayr, an, "%s %s -> %d", id, be, s.rakam);
    char b[700];
    int u;
    if (metin) u = snprintf(b, sizeof b, "%d\n", s.rakam);
    else {
        u = snprintf(b, sizeof b,
                     "{\"digit\":%d,\"model\":\"%s\",\"backend\":\"%s\",\"inference_us\":%llu,\"total_us\":%llu,"
                     "\"score_type\":\"%s\",\"margin\":%d,\"scores\":[", s.rakam, id, be,
                     (unsigned long long)(t2 - t1), (unsigned long long)(simdi_us() - t0), oylu ? "votes" : "logits",
                     (int)s.pay);
        for (int c = 0; c < 10; c++) u += snprintf(b + u, sizeof b - u, "%s%d", c ? "," : "", (int)s.skor[c]);
        u += snprintf(b + u, sizeof b - u, "]}\n");
    }
    yanit(fd, 200, metin ? "text/plain" : "application/json", b, (size_t)u);
    return 200;
#undef RED
}

static int esit(const char *a, const char *b) { /* sabit süreli karşılaştırma */
    size_t n = strlen(b), m = strlen(a);
    unsigned f = (unsigned)(n ^ m);
    for (size_t i = 0; i < n; i++) f |= (unsigned char)b[i] ^ (unsigned char)a[m ? i % m : 0];
    return !f;
}

static void isle(int fd, const char *ip) {
    char *b = malloc(MAX_BASLIK + MAX_GOVDE + 1);
    char yol[160] = "-", ayr[140] = "", metod[8] = "", tur[64] = "", key[128] = "";
    uint64_t t0 = simdi_us(), son = t0 + 5000000; /* istek en çok 5 sn'de gelmeli */
    size_t n = 0;
    char *govde = NULL;
    long cl = 0;
    int kod = 400;
    if (!b) return;
    for (;;) {
        struct pollfd pf = {fd, POLLIN, 0};
        int64_t kalan = (int64_t)(son - simdi_us()) / 1000;
        if (kalan <= 0 || poll(&pf, 1, (int)kalan) <= 0) goto bitir;
        ssize_t r = recv(fd, b + n, MAX_BASLIK + MAX_GOVDE - n, 0);
        if (r <= 0) goto bitir;
        n += (size_t)r;
        b[n] = 0;
        if (!govde) {
            char *e = strstr(b, "\r\n\r\n");
            if (!e) {
                if (n >= MAX_BASLIK) { hata_yaniti(fd, kod = 413, "headers too large"); goto bitir; }
                continue;
            }
            govde = e + 4;
            if (govde - b > MAX_BASLIK) { hata_yaniti(fd, kod = 413, "headers too large"); goto bitir; }
            *e = 0;
            if (sscanf(b, "%7s %159s", metod, yol) != 2) { hata_yaniti(fd, 400, "bad request"); goto bitir; }
            for (char *s = strstr(b, "\r\n"); s; s = strstr(s, "\r\n")) {
                s += 2;
                if (!strncasecmp(s, "Content-Length:", 15)) cl = strtol(s + 15, NULL, 10);
                else if (!strncasecmp(s, "Content-Type:", 13)) sscanf(s + 13, " %63[^\r\n]", tur);
                else if (!strncasecmp(s, "X-API-Key:", 10)) sscanf(s + 10, " %127[^\r\n]", key);
                else if (!strncasecmp(s, "Transfer-Encoding:", 18)) { hata_yaniti(fd, 400, "chunked not supported"); goto bitir; }
                else if (!strncasecmp(s, "Expect:", 7)) gonder(fd, "HTTP/1.1 100 Continue\r\n\r\n", 25);
            }
            if (cl < 0 || cl > MAX_GOVDE) { hata_yaniti(fd, kod = 413, "body too large"); goto bitir; }
        }
        if (b + n - govde >= cl) break;
    }
    govde[cl] = 0;
    char *q = strchr(yol, '?');
    if (q) *q++ = 0;
    char gerekli[128];
    pthread_mutex_lock(&ak);
    memcpy(gerekli, anahtar, sizeof gerekli);
    pthread_mutex_unlock(&ak);
    if (!strcmp(yol, "/") && !strcmp(metod, "GET") && sayfa)
        yanit(fd, kod = 200, "text/html; charset=utf-8", sayfa, sayfa_n);
    else if (*gerekli && !esit(key, gerekli))
        hata_yaniti(fd, kod = 401, "missing or wrong X-API-Key");
    else if (!strcmp(yol, "/api/v1/models")) {
        if (strcmp(metod, "GET")) hata_yaniti(fd, kod = 405, "use GET");
        else { modeller_json(fd); kod = 200; }
    } else if (!strcmp(yol, "/api/v1/classify")) {
        if (strcmp(metod, "POST")) hata_yaniti(fd, kod = 405, "use POST");
        else kod = siniflandir(fd, q, tur, (uint8_t *)govde, (size_t)cl, ayr, sizeof ayr);
    } else
        hata_yaniti(fd, kod = 404, "not found");
bitir:
    /* günlüğe yalnız yazdırılabilir karakterler */
    for (char *p = yol; *p; p++)
        if (*p < 33 || *p > 126) *p = '?';
    yol[60] = 0;
    gunlukle(ip, yol, kod, ayr, simdi_us() - t0);
    free(b);
}

static void *baglanti(void *arg) {
    int fd = (int)(intptr_t)arg;
    struct sockaddr_storage sa;
    socklen_t l = sizeof sa;
    char ip[64] = "?";
    if (!getpeername(fd, (struct sockaddr *)&sa, &l))
        getnameinfo((struct sockaddr *)&sa, l, ip, sizeof ip, NULL, 0, NI_NUMERICHOST);
    isle(fd, ip);
    /* okunmamış veri varken kapatmak yanıtı RST ile düşürebilir: önce yazma yönünü kapat, kalanı tüket */
    shutdown(fd, SHUT_WR);
    char bos[512];
    for (int i = 0; i < 256; i++) {
        struct pollfd pf = {fd, POLLIN, 0};
        if (poll(&pf, 1, 200) <= 0 || recv(fd, bos, sizeof bos, 0) <= 0) break;
    }
    close(fd);
    pthread_mutex_lock(&ak);
    aktif--;
    pthread_mutex_unlock(&ak);
    return NULL;
}

static int dinle(const char *ip, int port) {
    struct addrinfo h, *r;
    char p[8];
    memset(&h, 0, sizeof h);
    h.ai_flags = AI_NUMERICHOST | AI_NUMERICSERV;
    h.ai_socktype = SOCK_STREAM;
    snprintf(p, sizeof p, "%d", port);
    if (getaddrinfo(ip, p, &h, &r)) return -1;
    int fd = socket(r->ai_family, SOCK_STREAM, 0), bir = 1;
    if (fd >= 0) {
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &bir, sizeof bir);
        if (bind(fd, r->ai_addr, r->ai_addrlen) || listen(fd, 64)) { close(fd); fd = -1; }
        else fcntl(fd, F_SETFL, O_NONBLOCK);
    }
    freeaddrinfo(r);
    return fd;
}

static void *dinleme(void *arg) {
    struct pollfd pf[MAX_ADRES + 1];
    int n = 0;
    (void)arg;
    for (;;) {
        /* istenen adres listesine göre dinleyicileri yeniden kur */
        char istenen[1024], acik[1024] = "";
        for (int i = 1; i <= n; i++) close(pf[i].fd);
        n = 0;
        pthread_mutex_lock(&ak);
        int devam = calisiyor, port = port_no;
        memcpy(istenen, adresler, sizeof istenen);
        pthread_mutex_unlock(&ak);
        if (!devam) return NULL;
        pf[0].fd = borular[0];
        pf[0].events = POLLIN;
        size_t u = 0;
        char *kayit, *ip;
        for (ip = strtok_r(istenen, "\n", &kayit); ip && n < MAX_ADRES; ip = strtok_r(NULL, "\n", &kayit)) {
            int fd = dinle(ip, port);
            if (fd < 0) continue;
            pf[++n].fd = fd;
            pf[n].events = POLLIN;
            if (u + 80 < sizeof acik) u += snprintf(acik + u, sizeof acik - u, "%s\n", ip);
        }
        pthread_mutex_lock(&ak);
        memcpy(bagli, acik, sizeof bagli);
        pthread_mutex_unlock(&ak);
        for (;;) {
            if (poll(pf, (nfds_t)n + 1, -1) < 0) { if (errno == EINTR) continue; break; }
            if (pf[0].revents) {
                char c[32];
                if (read(borular[0], c, sizeof c) < 0) {}
                break;
            }
            int bozuk = 0;
            for (int i = 1; i <= n; i++) {
                if (pf[i].revents & (POLLERR | POLLNVAL)) bozuk = 1;
                if (!(pf[i].revents & POLLIN)) continue;
                int fd = accept(pf[i].fd, NULL, NULL);
                if (fd < 0) continue;
                fcntl(fd, F_SETFL, 0);
                struct timeval tv = {5, 0};
                setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
                int dolu = 1; /* yer açılmasını en çok 2 sn bekle; bu sırada yeniler çekirdek kuyruğunda bekler */
                for (int d = 0; d < 200 && dolu; d++) {
                    pthread_mutex_lock(&ak);
                    dolu = aktif >= MAX_BAGLANTI;
                    if (!calisiyor) d = 200; /* durdurma bekletilmesin */
                    if (!dolu) aktif++;
                    pthread_mutex_unlock(&ak);
                    if (dolu) usleep(10000);
                }
                pthread_t t;
                if (dolu) {
                    char bos[1024];
                    hata_yaniti(fd, 503, "busy");
                    shutdown(fd, SHUT_WR);
                    while (recv(fd, bos, sizeof bos, MSG_DONTWAIT) > 0) {}
                    close(fd);
                    gunlukle("?", "-", 503, "busy", 0);
                }
                else if (pthread_create(&t, NULL, baglanti, (void *)(intptr_t)fd)) {
                    close(fd);
                    pthread_mutex_lock(&ak);
                    aktif--;
                    pthread_mutex_unlock(&ak);
                } else
                    pthread_detach(t);
            }
            if (bozuk) { usleep(500000); break; }
        }
    }
}

static void durt(void) {
    if (borular[1] >= 0 && write(borular[1], "x", 1) < 0) {}
}

void sunucu_adresler(const char *l) {
    pthread_mutex_lock(&ak);
    static uint64_t son_deneme;
    int degisti = strcmp(adresler, l) != 0;
    /* bağlanamayan adres varsa seyrek yeniden dene */
    if (!degisti && strlen(l) != strlen(bagli) && simdi_us() - son_deneme > 30000000) degisti = 1;
    if (degisti) son_deneme = simdi_us();
    snprintf(adresler, sizeof adresler, "%s", l);
    if (degisti) durt();
    pthread_mutex_unlock(&ak);
}

int sunucu_baslat(int port) {
    if (calisiyor) return 0;
    if (pipe(borular)) return -1;
    fcntl(borular[0], F_SETFL, O_NONBLOCK);
    fcntl(borular[1], F_SETFL, O_NONBLOCK);
    port_no = port;
    calisiyor = 1;
    if (pthread_create(&dinleyici, NULL, dinleme, NULL)) {
        calisiyor = 0;
        close(borular[0]);
        close(borular[1]);
        borular[0] = borular[1] = -1;
        return -1;
    }
    return 0;
}

void sunucu_durdur(void) {
    pthread_mutex_lock(&ak);
    int vardi = calisiyor;
    calisiyor = 0;
    bagli[0] = 0;
    pthread_mutex_unlock(&ak);
    if (!vardi) return;
    durt();
    pthread_join(dinleyici, NULL);
    pthread_mutex_lock(&ak);
    bagli[0] = 0;
    close(borular[0]);
    close(borular[1]);
    borular[0] = borular[1] = -1;
    pthread_mutex_unlock(&ak);
}
