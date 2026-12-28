/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 A. Akif T.
 * Python boru hattının ürettiği C başlıklarını (model*.h, rakam_model*.h) derlemeden, çalışma anında okur.
 * Dosya güvenilmez girdi sayılır: her boyut ve indis çıkarımdan önce denetlenir. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "core.h"

#define MAX_DOSYA (32u << 20)
/* İkili biçimde ("RKM1", tools/paketle.py) dizi gövdesi {@ofset}: ham veri metnin ardındadır. */
#define HATA(...) do { snprintf(err, errn, __VA_ARGS__); goto hata; } while (0)

typedef struct { char ad[80], tip[24]; long n; const char *govde, *son; } Dizi;
typedef struct { Dizi *d; int n, cap; const unsigned char *veri; size_t nveri; } Diziler;

static void yorum_sil(char *s) {
    while (*s) {
        if (s[0] == '/' && s[1] == '*') {
            char *e = strstr(s + 2, "*/");
            char *f = e ? e + 2 : s + strlen(s);
            memset(s, ' ', (size_t)(f - s));
            s = f;
        } else if (s[0] == '/' && s[1] == '/') {
            while (*s && *s != '\n') *s++ = ' ';
        } else if (*s == '"') { /* dize içindeki // yorum değildir */
            for (s++; *s && *s != '"'; s++) {}
            if (*s) s++;
        } else s++;
    }
}

static const char *bosluk(const char *p) { while (isspace((unsigned char)*p)) p++; return p; }

static const char *ad_oku(const char *p, char *cik, size_t n) {
    size_t i = 0;
    p = bosluk(p);
    while (isalnum((unsigned char)*p) || *p == '_') { if (i + 1 < n) cik[i++] = *p; p++; }
    cik[i] = 0;
    return p;
}

/* "static const TIP AD[N] = { ... };" bildirimlerini toplar */
static int tara(const char *s, Diziler *ds) {
    const char *p = s;
    while ((p = strstr(p, "static const "))) {
        Dizi d;
        memset(&d, 0, sizeof d);
        p = ad_oku(p + 13, d.tip, sizeof d.tip);
        p = bosluk(ad_oku(p, d.ad, sizeof d.ad));
        d.n = -1;
        if (*p == '[') { char *e; d.n = strtol(p + 1, &e, 10); if (*e != ']') return -1; p = bosluk(e + 1); }
        if (*p != '=') return -1;
        p = bosluk(p + 1);
        if (*p != '{') return -1;
        int derinlik = 0;
        d.govde = p + 1;
        for (; *p; p++) {
            if (*p == '{') derinlik++;
            else if (*p == '}' && --derinlik == 0) break;
            else if (*p == '"') { for (p++; *p && *p != '"'; p++) {} if (!*p) return -1; }
        }
        if (!*p) return -1;
        d.son = p;
        if (ds->n == ds->cap) {
            if (ds->cap >= 256) return -1;
            ds->cap = ds->cap ? ds->cap * 2 : 32;
            Dizi *y = realloc(ds->d, (size_t)ds->cap * sizeof *y);
            if (!y) return -1;
            ds->d = y;
        }
        ds->d[ds->n++] = d;
    }
    return 0;
}

static const Dizi *bul(const Diziler *ds, const char *ad) {
    for (int i = 0; i < ds->n; i++)
        if (!strcmp(ds->d[i].ad, ad)) return &ds->d[i];
    return NULL;
}

/* Diziyi okur: eleman sayısı bildirilene ve beklenene eşit, her değer [alt, ust] aralığında olmalı. */
static void *sayilar(Model *m, const Diziler *ds, const char *ad, const char *tip, long beklenen,
                     double alt, double ust) {
    const Dizi *d = bul(ds, ad);
    if (!d || strcmp(d->tip, tip) || d->n != beklenen || beklenen <= 0 || beklenen > (8L << 20)) return NULL;
    int kesirli = !strcmp(tip, "float");
    size_t boy = strstr(tip, "int8") ? 1 : strstr(tip, "int16") ? 2 : 4;
    const char *p = d->govde;
    void *b;
    if (*p == '@') { /* ikili veri: sınır ve aralık denetimi metinle aynı */
        char *e;
        unsigned long long o = strtoull(p + 1, &e, 10);
        size_t uz = (size_t)beklenen * boy;
        if (!ds->veri || e != d->son || o > ds->nveri || uz > ds->nveri - (size_t)o) return NULL;
        b = (void *)(uintptr_t)(ds->veri + o);
        if ((uintptr_t)b % boy) return NULL; /* paketle.py hep 4'e hizalar */
        for (long i = 0; i < beklenen; i++) {
            double v = kesirli ? (double)((float *)b)[i]
                     : !strcmp(tip, "int8_t") ? (double)((int8_t *)b)[i] : !strcmp(tip, "uint8_t") ? (double)((uint8_t *)b)[i]
                     : !strcmp(tip, "int16_t") ? (double)((int16_t *)b)[i] : !strcmp(tip, "uint16_t") ? (double)((uint16_t *)b)[i]
                     : !strcmp(tip, "int32_t") ? (double)((int32_t *)b)[i] : (double)((uint32_t *)b)[i];
            if (!(v >= alt && v <= ust)) return NULL;
        }
        m->bayt += uz;
        return b;
    }
    if (m->nbellek >= (int)(sizeof m->bellek / sizeof m->bellek[0])) return NULL;
    b = malloc((size_t)beklenen * boy);
    if (!b) return NULL;
    m->bellek[m->nbellek++] = b;
    for (long i = 0; i < beklenen; i++) {
        char *e;
        double v;
        p = bosluk(p);
        if (kesirli) v = strtod(p, &e);
        else v = (double)strtoll(p, &e, 10);
        if (e == p || !(v >= alt && v <= ust)) return NULL;
        if (kesirli && *e == 'f') e++;
        p = bosluk(e);
        if (*p == ',') p++;
        else if (i + 1 < beklenen) return NULL;
        if (kesirli) ((float *)b)[i] = (float)v;
        else if (boy == 1) ((uint8_t *)b)[i] = (uint8_t)(int)v;
        else if (boy == 2) ((uint16_t *)b)[i] = (uint16_t)(int)v;
        else ((uint32_t *)b)[i] = (uint32_t)(int64_t)v;
    }
    if (bosluk(p) != d->son) return NULL;
    m->bayt += (size_t)beklenen * boy;
    return b;
}

static int tanim(const char *s, const char *ad, long *v) {
    char ara[64];
    snprintf(ara, sizeof ara, "#define %s ", ad);
    const char *p = strstr(s, ara);
    if (!p) return -1;
    *v = strtol(p + strlen(ara), NULL, 10);
    return 0;
}

static int svm_kur(Model *m, const char *s, const Diziler *ds, char *err, size_t errn) {
    long k, nsv, kay, nk;
    Svm *v = &m->svm;
    if (tanim(s, "MODEL_K", &k) || tanim(s, "MODEL_NSV", &nsv) || tanim(s, "MODEL_KAYDIR", &kay) ||
        tanim(s, "MODEL_NKABA", &nk)) HATA("SVM tanımları eksik");
    if (k < 1 || k > MAX_K || nsv < 1 || nsv > 100000 || kay < 0 || kay > 20 || nk < 1 || nk > (1 << 20))
        HATA("SVM boyutları sınır dışı");
    v->k = (int)k; v->nsv = (int)nsv; v->kay = (int)kay; v->nkaba = (int)nk;
    v->bas = sayilar(m, ds, "model_sv_bas", "uint16_t", 11, 0, 65535);
    v->ort = sayilar(m, ds, "model_ort", "uint8_t", 784, 0, 255);
    v->pca = sayilar(m, ds, "model_pca", "int8_t", k * 784, -128, 127);
    v->carpan = sayilar(m, ds, "model_pca_carpan", "float", k, -1e9, 1e9);
    v->kayma = sayilar(m, ds, "model_pca_kayma", "float", k, -1e9, 1e9);
    v->sv = sayilar(m, ds, "model_sv", "int8_t", nsv * k, -128, 127);
    v->coef = sayilar(m, ds, "model_coef", "int16_t", nsv * 9, -32768, 32767);
    v->rho = sayilar(m, ds, "model_rho", "float", 45, -1e30, 1e30);
    v->ince = sayilar(m, ds, "model_ustel_ince", "float", 1L << kay, 0, 1.001);
    v->kaba = sayilar(m, ds, "model_ustel_kaba", "float", nk, 0, 1.001);
    if (!v->bas || !v->ort || !v->pca || !v->carpan || !v->kayma || !v->sv || !v->coef || !v->rho || !v->ince || !v->kaba)
        HATA("SVM tablosu eksik ya da bozuk");
    for (int c = 0; c < 10; c++)
        if (v->bas[c] > v->bas[c + 1]) HATA("sınıf sınırları sırasız");
    if (v->bas[0] != 0 || v->bas[10] != nsv) HATA("sınıf sınırları destek vektörü sayısına uymuyor");
    m->tur = T_SVM;
    snprintf(m->ad, sizeof m->ad, "PCA(%ld)+RBF SVM, %ld SV", k, nsv);
    return 0;
hata:
    return -1;
}

static int ondalik(const char *s, const char *ad, float *v) {
    char ara[64];
    snprintf(ara, sizeof ara, "#define %s ", ad);
    const char *p = strstr(s, ara);
    if (!p) return -1;
    char *e;
    *v = (float)strtod(p + strlen(ara), &e); /* strtof Android 5.0 öncesi libc'de yok */
    return e != p + strlen(ara) && *v > -1e30f && *v < 1e30f ? 0 : -1;
}

/* PCA(k)+SVM, polinom3 ya da sigmoid çekirdek */
static int cekirdek_kur(Model *m, const char *s, const Diziler *ds, char *err, size_t errn) {
    long k, nsv, sig, nt = 0;
    Svm *v = &m->svm;
    if (tanim(s, "MODEL_K", &k) || tanim(s, "MODEL_NSV", &nsv) || tanim(s, "MODEL_SIGMOID", &sig) ||
        ondalik(s, "MODEL_CARPAN", &v->olcek) || ondalik(s, "MODEL_SABIT", &v->sabit))
        HATA("SVM tanımları eksik");
    if (k < 1 || k > MAX_K || nsv < 1 || nsv > 100000 || (sig && (tanim(s, "MODEL_NTANH", &nt) || nt < 2 || nt > 65536)))
        HATA("SVM boyutları sınır dışı");
    v->k = (int)k; v->nsv = (int)nsv; v->sigmoid = sig != 0; v->ntanh = (int)nt;
    v->bas = sayilar(m, ds, "model_sv_bas", "uint16_t", 11, 0, 65535);
    v->pca = sayilar(m, ds, "model_pca", "int8_t", k * 784, -128, 127);
    v->carpan = sayilar(m, ds, "model_pca_carpan", "float", k, -1e9, 1e9);
    v->kayma = sayilar(m, ds, "model_pca_kayma", "float", k, -1e9, 1e9);
    v->sv = sayilar(m, ds, "model_sv", "int8_t", nsv * k, -128, 127);
    v->coef = sayilar(m, ds, "model_coef", "int16_t", nsv * 9, -32768, 32767);
    v->rho = sayilar(m, ds, "model_rho", "float", 45, -1e30, 1e30);
    if (sig) v->tanh = sayilar(m, ds, "model_tanh", "float", nt, -1.001, 1.001);
    if (!v->bas || !v->pca || !v->carpan || !v->kayma || !v->sv || !v->coef || !v->rho || (sig && !v->tanh))
        HATA("SVM tablosu eksik ya da bozuk");
    for (int c = 0; c < 10; c++)
        if (v->bas[c] > v->bas[c + 1]) HATA("sınıf sınırları sırasız");
    if (v->bas[0] != 0 || v->bas[10] != nsv) HATA("sınıf sınırları destek vektörü sayısına uymuyor");
    m->tur = T_CEKIRDEK;
    snprintf(m->ad, sizeof m->ad, "PCA(%ld)+%s SVM, %ld SV", k, sig ? "sigmoid" : "poly3", nsv);
    return 0;
hata:
    return -1;
}

static int acik_kur(Model *m, const char *s, const Diziler *ds, char *err, size_t errn) {
    long k, ik, terim;
    Acik *v = &m->acik;
    if (tanim(s, "MODEL_K", &k) || tanim(s, "MODEL_IKINCI", &ik) || tanim(s, "MODEL_TERIM", &terim))
        HATA("SVM tanımları eksik");
    if (k < 1 || k > 128 || terim != (ik ? k * (k + 1) / 2 + k : k)) HATA("SVM boyutları sınır dışı");
    v->k = (int)k; v->ikinci = ik != 0; v->terim = (int)terim;
    v->pca = sayilar(m, ds, "model_pca", "int8_t", k * 784, -128, 127);
    v->carpan = sayilar(m, ds, "model_pca_carpan", "float", k, -1e9, 1e9);
    v->kayma = sayilar(m, ds, "model_pca_kayma", "float", k, -1e9, 1e9);
    v->carp = sayilar(m, ds, "model_terim", "uint16_t", terim, 0, 65535);
    v->w = sayilar(m, ds, "model_w", "int8_t", 45 * terim, -128, 127);
    v->esik = sayilar(m, ds, "model_esik", "int32_t", 45, -2147483648.0, 2147483647.0);
    if (!v->pca || !v->carpan || !v->kayma || !v->carp || !v->w || !v->esik) HATA("SVM tablosu eksik ya da bozuk");
    m->tur = T_ACIK;
    snprintf(m->ad, sizeof m->ad, "PCA(%ld)+%s SVM", k, ik ? "poly2" : "linear");
    return 0;
hata:
    return -1;
}

static int orman_kur(Model *m, const char *s, const Diziler *ds, char *err, size_t errn) {
    long agac;
    Orman *o = &m->orman;
    const Dizi *dd = bul(ds, "orman_dugum"), *dy = bul(ds, "orman_yaprak");
    if (tanim(s, "ORMAN_AGAC", &agac) || !dd || !dy) HATA("orman tanımları eksik (.c ormanı tools/paketle.py ile çevirin)");
    if (agac < 1 || agac > 4096 || dy->n < 10 || dy->n % 10 || dd->n < 1) HATA("orman boyutları sınır dışı");
    o->agac = (int)agac; o->ndugum = (int)dd->n; o->nyaprak = (int)(dy->n / 10);
    o->kok = sayilar(m, ds, "orman_kok", "uint32_t", agac, 0, dd->n - 1);
    o->dugum = sayilar(m, ds, "orman_dugum", "uint32_t", dd->n, 0, 4294967295.0);
    o->yaprak = sayilar(m, ds, "orman_yaprak", "uint16_t", dy->n, 0, 65535);
    if (!o->kok || !o->dugum || !o->yaprak) HATA("orman tablosu bozuk");
    for (long i = 0; i < dd->n; i++) { /* her yol ileri gider ve dizinin içinde biter */
        uint32_t x = o->dugum[i];
        if ((x >> 22) == 1023u) {
            if ((x & 0x3FFFFFu) >= (uint32_t)o->nyaprak) HATA("orman: yaprak sınır dışı");
        } else if ((x >> 22) >= 784 || !(x & 0x3FFFu) || i + (long)(x & 0x3FFFu) + 1 >= dd->n)
            HATA("orman: düğüm sınır dışı");
    }
    m->tur = T_ORMAN;
    snprintf(m->ad, sizeof m->ad, "Random forest, %ld trees", agac);
    return 0;
hata:
    return -1;
}

/* {..},{..} içinden bir sonraki alanı virgüle kadar okur */
static const char *alan(const char *p, char *cik, size_t n) {
    size_t i = 0;
    p = bosluk(p);
    if (*p == '"') {
        for (p++; *p && *p != '"'; p++) if (i + 1 < n) cik[i++] = *p;
        if (*p) p++;
    } else
        for (; *p && *p != ',' && *p != '}'; p++)
            if (!isspace((unsigned char)*p) && i + 1 < n) cik[i++] = *p;
    cik[i] = 0;
    p = bosluk(p);
    return *p == ',' ? p + 1 : p;
}

static int ag_kur(Model *m, const Diziler *ds, const Dizi *md, char *err, size_t errn) {
    char f[6][80], a[10][80];
    const char *p = md->govde;
    for (int i = 0; i < 6; i++) p = alan(p, f[i], sizeof f[i]);
    /* n, kat, ram, red, ad, anlam */
    long n = strtol(f[0], NULL, 10);
    if (n < 1 || n > MAX_KATMAN) HATA("katman sayısı sınır dışı");
    const Dizi *kd = bul(ds, f[1]);
    if (!kd || strcmp(kd->tip, "RakamKatman") || kd->n != n) HATA("katman tablosu bulunamadı");
    long long red = !strncmp(f[3], "(-2147483647", 12) ? INT32_MIN : strtoll(f[3], NULL, 10);
    if (red < INT32_MIN || red > INT32_MAX) HATA("ret eşiği sınır dışı");

    p = kd->govde;
    int H = 28, onceki_evrisim = 1;
    long boy = 784, kanal = 1;
    uint32_t en_cikis = 0, tampon = 0;
    for (long i = 0; i < n; i++) {
        p = bosluk(p);
        if (*p != '{') HATA("katman kaydı bozuk");
        p++;
        for (int j = 0; j < 10; j++) p = alan(p, a[j], sizeof a[j]);
        p = bosluk(p);
        if (*p != '}') HATA("katman kaydı bozuk");
        p = bosluk(p + 1);
        if (*p == ',') p++;
        RakamKatman *k = &m->kat[i];
        int tur = !strcmp(a[0], "RK_EVRISIM") ? RK_EVRISIM : !strcmp(a[0], "RK_TAM") ? RK_TAM :
                  !strcmp(a[0], "RK_TAM_SEYREK") ? RK_TAM_SEYREK : -1;
        long h = strtol(a[1], NULL, 10), gir = strtol(a[2], NULL, 10), cik = strtol(a[3], NULL, 10);
        int son = i + 1 == n;
        if (tur < 0 || cik < 1 || cik > 4096 || gir < 1 || gir > 16384) HATA("katman %ld: sınır dışı", i);
        long nw;
        if (tur == RK_EVRISIM) {
            if (!onceki_evrisim || h != H || H < 2 || gir != kanal || cik > 512 || son)
                HATA("katman %ld: evrişim zinciri tutarsız", i);
            nw = 9 * gir * cik;
            H /= 2;
            kanal = cik;
            boy = (long)H * H * cik;
            uint32_t t = (uint32_t)(2 * h * cik + 9 * gir);
            if (t > tampon) tampon = t;
        } else {
            if (gir != boy || (tur == RK_TAM_SEYREK && i != 0)) HATA("katman %ld: girdi boyu tutarsız", i);
            nw = gir * cik;
            boy = cik;
            onceki_evrisim = 0;
            if (tur == RK_TAM_SEYREK && (uint32_t)(4 * cik) > tampon) tampon = (uint32_t)(4 * cik);
        }
        if (nw > (4L << 20)) HATA("katman %ld çok büyük", i);
        k->tur = (uint8_t)tur; k->H = (uint8_t)h; k->gir = (uint16_t)gir; k->cik = (uint16_t)cik;
        k->w = sayilar(m, ds, a[4], "int8_t", nw, -128, 127);
        k->b = sayilar(m, ds, a[5], "int32_t", cik, -1e9, 1e9);
        if (!k->w || !k->b) HATA("katman %ld: ağırlıklar bozuk", i);
        if (!son) {
            k->tavan = sayilar(m, ds, a[6], "int32_t", cik, 0, 2147483647.0);
            k->carp = sayilar(m, ds, a[7], "uint16_t", cik, 0, 65535);
            k->k1 = sayilar(m, ds, a[8], "uint8_t", cik, 0, 31);
            k->k2 = sayilar(m, ds, a[9], "uint8_t", cik, 0, 31);
            if (!k->tavan || !k->carp || !k->k1 || !k->k2) HATA("katman %ld: ölçek tabloları bozuk", i);
            if ((uint32_t)boy > en_cikis) en_cikis = (uint32_t)boy;
        }
    }
    m->son_n = (int)boy;
    m->ag.anlam = NULL;
    if (strcmp(f[5], "0")) {
        if (boy > 64) HATA("alt sınıf sayısı sınır dışı");
        m->ag.anlam = sayilar(m, ds, f[5], "uint8_t", boy, 0, 255);
        if (!m->ag.anlam) HATA("anlam tablosu bozuk");
    } else if (boy != 10) HATA("son katman 10 çıkışlı değil");
    m->ag.n = (uint8_t)n;
    m->ag.kat = m->kat;
    m->ag.red_esik = (int32_t)red;
    /* Başlıktaki RAM değerine güvenilmez, yeniden hesaplanır */
    m->ag_ram = 2 * ((en_cikis + 3) & ~3u) + ((tampon + 3) & ~3u) + 64;
    m->ag.ram = m->ag_ram;
    m->tur = T_AG;
    snprintf(m->ad, sizeof m->ad, "%s %.50s", m->kat[0].tur == RK_EVRISIM ? "CNN" : n > 1 ? "MLP" : "Softmax", f[4]);
    for (char *q = m->ad; *q; q++) /* ad listelerde ve JSON'da geçer: yalnız yazdırılabilir ASCII */
        if (*q < 32 || *q > 126 || *q == '"' || *q == '\\') *q = '_';
    m->ag.ad = m->ad;
    return 0;
hata:
    return -1;
}

Model *model_yukle(const char *yol, const char *id, char *err, size_t errn) {
    Model *m = NULL;
    char *s = NULL;
    Diziler ds = {0};
    FILE *f = fopen(yol, "rb");
    if (!f) HATA("dosya açılamadı");
    if (fseek(f, 0, SEEK_END)) HATA("dosya okunamadı");
    long n = ftell(f);
    if (n <= 0 || (unsigned long)n > MAX_DOSYA) HATA("dosya boş ya da 32 MB'tan büyük");
    rewind(f);
    m = calloc(1, sizeof *m);
    if (!m) HATA("bellek yetmedi");
    char bas[8] = "";
    char *metin;
    if (n >= 8 && fread(bas, 1, 4, f) == 4 && !memcmp(bas, "RKM2", 4)) {
        void *h = mmap(NULL, (size_t)n, PROT_READ, MAP_PRIVATE, fileno(f), 0);
        if (h == MAP_FAILED) HATA("dosya eşlenemedi");
        m->harita = h;
        m->nharita = (size_t)n;
        snprintf(m->id, sizeof m->id, "%s", id);
        m->etkin = 1;
        if (son_kur(m, h, (size_t)n, err, errn)) goto hata;
        fclose(f);
        return m;
    }
    rewind(f);
    if (n >= 8 && fread(bas, 1, 8, f) == 8 && !memcmp(bas, "RKM1", 4)) {
        /* Tablolar RAM'e kopyalanmaz: dosya salt okunur eşlenir, sistem bellek darlığında sayfaları bırakabilir. */
        uint32_t uz;
        memcpy(&uz, bas + 4, 4);
        if (uz < 1 || uz > (uint32_t)(n - 8)) HATA("ikili model bozuk");
        void *h = mmap(NULL, (size_t)n, PROT_READ, MAP_PRIVATE, fileno(f), 0);
        if (h == MAP_FAILED) HATA("dosya eşlenemedi");
        m->harita = h;
        m->nharita = (size_t)n;
        ds.veri = (const unsigned char *)h + 8 + uz;
        ds.nveri = (size_t)n - 8 - uz;
        s = malloc((size_t)uz + 1);
        if (!s) HATA("bellek yetmedi");
        memcpy(s, (const char *)h + 8, uz);
        s[uz] = 0;
    } else {
        rewind(f);
        s = malloc((size_t)n + 1);
        if (!s) HATA("bellek yetmedi");
        if (fread(s, 1, (size_t)n, f) != (size_t)n) HATA("dosya okunamadı");
        s[n] = 0;
    }
    metin = s;
    yorum_sil(metin);
    if (strstr(metin, "orman_dugum_tablo")) HATA("orman .c dosyası önce tools/paketle.py ile çevrilmeli");
    if (tara(metin, &ds)) HATA("sözdizimi tanınmadı");
    snprintf(m->id, sizeof m->id, "%s", id);
    m->etkin = 1;
    const Dizi *md = NULL;
    for (int i = 0; i < ds.n; i++)
        if (!strcmp(ds.d[i].tip, "RakamModel") && ds.d[i].n < 0) { md = &ds.d[i]; break; }
    long t;
    int r;
    if (md) r = ag_kur(m, &ds, md, err, errn);
    else if (bul(&ds, "orman_kok")) r = orman_kur(m, metin, &ds, err, errn);
    else if (bul(&ds, "model_w")) r = acik_kur(m, metin, &ds, err, errn);
    else if (bul(&ds, "model_sv"))
        r = tanim(metin, "MODEL_SIGMOID", &t) ? svm_kur(m, metin, &ds, err, errn) : cekirdek_kur(m, metin, &ds, err, errn);
    else HATA("bilinen bir model dosyası değil");
    if (r) goto hata;
    fclose(f);
    free(s);
    free(ds.d);
    return m;
hata:
    if (f) fclose(f);
    free(s);
    free(ds.d);
    if (m) model_sil(m);
    return NULL;
}

void model_sil(Model *m) {
    if (!m) return;
    vk_model_birak(m);
    for (int i = 0; i < m->nbellek; i++) free(m->bellek[i]);
    if (m->harita) munmap(m->harita, m->nharita);
    free(m);
}
