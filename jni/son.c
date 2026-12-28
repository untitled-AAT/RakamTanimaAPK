/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 A. Akif T.
 * "RKM2" modelleri: sigmoid SVM, açık (doğrusal / 2. derece) SVM, rastgele orman, softmax. Hesap sırası MNIST_MINI
 * c/svm.c ve c/basit.c ile aynıdır; yalnız on rakamın skorları da döndürülür. Dosya güvenilmez sayılır. */
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include "core.h"

/* 4.0.3 libm'inde tanhf doğrulanmadığı için: e^x = 2^n e^r (|r| <= ln2/2), çift duyarlıkta Taylor açılımı */
static float tanh_f(float u) {
    if (!(u > -20.0f)) return -1.0f;
    if (u >= 20.0f) return 1.0f;
    const double x = 2.0 * u, ln2 = 0.6931471805599453;
    const int n = (int)(x / ln2 + (x >= 0 ? 0.5 : -0.5));
    const double r = x - n * ln2;
    double e = 1.0, t = 1.0;
    for (int i = 1; i < 14; i++) { t *= r / i; e += t; }
    for (int i = 0; i < n; i++) e *= 2.0;
    for (int i = 0; i > n; i--) e *= 0.5;
    return (float)((e - 1.0) / (e + 1.0));
}

/* sıradaki dizi: sınır denetimli, 4'e hizalı */
static const void *al(const uint8_t *v, size_t n, size_t *o, uint64_t bayt) {
    if (bayt > n || *o > n - (size_t)bayt) return NULL;
    const void *p = v + *o;
    *o += (size_t)((bayt + 3) & ~(uint64_t)3);
    return p;
}

int son_kur(Model *m, const uint8_t *v, size_t n, char *err, size_t errn) {
    Son *s = &m->son;
    size_t o = 4;
    const uint32_t *h = al(v, n, &o, 16);
    const float *f = al(v, n, &o, 8);
    if (!h || !f) goto bozuk;
    s->alt = (int)h[0]; s->g = f[0]; s->r = f[1];
    if (s->alt == SON_SIGMOID || s->alt == SON_ACIK) {
        uint32_t k = h[1], sayi = h[2];
        if (k < 1 || k > 50 || sayi < 1 || sayi > 20000 || (s->alt == SON_ACIK && h[3] != 1 && h[3] != 2)) goto bozuk;
        s->k = (int)k; s->n = (int)sayi; s->derece = (int)h[3];
        if (s->alt == SON_SIGMOID && !(s->bas = al(v, n, &o, 22))) goto bozuk;
        s->pca = al(v, n, &o, k * 784u);
        s->carpan = al(v, n, &o, 4 * k);
        s->kayma = al(v, n, &o, 4 * k);
        if (!s->pca || !s->carpan || !s->kayma) goto bozuk;
        if (s->alt == SON_SIGMOID) {
            s->sv = al(v, n, &o, (uint64_t)sayi * k);
            s->coef = al(v, n, &o, (uint64_t)sayi * 18);
            s->rho = al(v, n, &o, 180);
            if (!s->sv || !s->coef || !s->rho) goto bozuk;
            if (s->bas[0] != 0 || s->bas[10] != sayi) goto bozuk;
            for (int c = 0; c < 10; c++) if (s->bas[c] > s->bas[c + 1]) goto bozuk;
            snprintf(m->ad, sizeof m->ad, "PCA(%u)+sigmoid SVM, %u SV", k, sayi);
        } else {
            if (sayi != (s->derece == 2 ? k * (k + 1) / 2 + k : k)) goto bozuk;
            s->sv = al(v, n, &o, 45ull * sayi);
            s->ince = al(v, n, &o, 4ull * sayi);
            s->olcek = al(v, n, &o, 180);
            s->rho = al(v, n, &o, 180);
            if (!s->sv || !s->ince || !s->olcek || !s->rho) goto bozuk;
            snprintf(m->ad, sizeof m->ad, "PCA(%u)+%s SVM", k, s->derece == 2 ? "poly2" : "linear");
        }
    } else if (s->alt == SON_ORMAN) {
        uint32_t agac = h[1], dugum = h[2];
        if (agac < 1 || agac > 4096 || dugum < 1 || dugum > (1u << 22)) goto bozuk;
        s->k = (int)agac; s->n = (int)dugum;
        s->kok = al(v, n, &o, 4ull * agac);
        s->piksel = al(v, n, &o, 2ull * dugum);
        s->esik = al(v, n, &o, dugum);
        s->sag = al(v, n, &o, 4ull * dugum);
        if (!s->kok || !s->piksel || !s->esik || !s->sag) goto bozuk;
        for (uint32_t t = 0; t < agac; t++) if (s->kok[t] < 0 || (uint32_t)s->kok[t] >= dugum) goto bozuk;
        /* iç düğümün iki çocuğu da ileridedir: yürüyüş biter ve sınır içinde kalır */
        for (uint32_t d = 0; d < dugum; d++) {
            int32_t g = s->sag[d];
            if (g >= 0 ? (uint32_t)g <= d || (uint32_t)g >= dugum || d + 1 >= dugum || s->piksel[d] >= 784 : g < -10)
                goto bozuk;
        }
        snprintf(m->ad, sizeof m->ad, "random forest, %u trees", agac);
    } else if (s->alt == SON_SOFTMAX) {
        s->W = al(v, n, &o, 4 * 7840);
        s->b = al(v, n, &o, 40);
        if (!s->W || !s->b) goto bozuk;
        snprintf(m->ad, sizeof m->ad, "softmax regression, float");
    } else
        goto bozuk;
    m->tur = T_SON;
    m->bayt = o;
    return 0;
bozuk:
    snprintf(err, errn, "RKM2 modeli bozuk ya da tanınmıyor");
    return -1;
}

void son_calistir(const Model *m, const uint8_t *g, Sonuc *cik) {
    const Son *s = &m->son;
    int32_t *skor = cik->skor;
    memset(skor, 0, sizeof cik->skor);
    if (s->alt == SON_ORMAN) {
        for (int t = 0; t < s->k; t++) {
            int32_t d = s->kok[t];
            while (s->sag[d] >= 0) d = g[s->piksel[d]] <= s->esik[d] ? d + 1 : s->sag[d];
            skor[-1 - s->sag[d]]++;
        }
    } else if (s->alt == SON_SOFTMAX) {
        const float *W = s->W;
        float a[10];
        int en = 0;
        for (int c = 0; c < 10; c++, W += 784) {
            a[c] = s->b[c];
            for (int i = 0; i < 784; i++) a[c] += W[i] * (float)g[i];
            if (a[c] > a[en]) en = c;
        }
        for (int c = 0; c < 10; c++) { /* gösterim: binde birlik logit */
            float x = a[c] * 1000.0f;
            skor[c] = (int32_t)(x > 2e9f ? 2e9f : x > -2e9f ? x : -2e9f);
        }
    } else {
        const int k = s->k;
        int32_t top[50] = {0};
        int8_t z[50];
        for (int i = 0; i < 784; i++) {
            const int32_t x = g[i];
            if (x)
                for (int r = 0; r < k; r++) top[r] += x * s->pca[r * 784 + i];
        }
        for (int r = 0; r < k; r++) {
            float v = (float)top[r] * s->carpan[r] - s->kayma[r];
            v += v >= 0.0f ? 0.5f : -0.5f;
            z[r] = (int8_t)(v > 127.0f ? 127.0f : v > -127.0f ? v : -127.0f);
        }
        if (s->alt == SON_ACIK) {
            for (int a = 0, p = 0; a < 10; a++)
                for (int b = a + 1; b < 10; b++, p++) {
                    const int8_t *w = s->sv + (int32_t)p * s->n;
                    const float *o = s->ince;
                    float d = 0.0f;
                    if (s->derece == 2)
                        for (int i = 0; i < k; i++)
                            for (int r = i; r < k; r++) d += (float)*w++ * *o++ * (float)(z[i] * z[r]);
                    for (int i = 0; i < k; i++) d += (float)*w++ * *o++ * (float)z[i];
                    skor[d * s->olcek[p] - s->rho[p] > 0.0f ? a : b]++;
                }
        } else {
            float t[10][9];
            memset(t, 0, sizeof t);
            for (int c = 0; c < 10; c++)
                for (int i = s->bas[c]; i < s->bas[c + 1]; i++) {
                    const int8_t *v = s->sv + (int32_t)i * k;
                    const int16_t *w = s->coef + (int32_t)i * 9;
                    int32_t d = 0;
                    for (int r = 0; r < k; r++) d += z[r] * v[r];
                    const float K = tanh_f(s->g * (float)d + s->r);
                    for (int j = 0; j < 9; j++) t[c][j] += K * (float)w[j];
                }
            for (int a = 0, p = 0; a < 10; a++)
                for (int b = a + 1; b < 10; b++, p++) skor[t[a][b - 1] + t[b][a] - s->rho[p] > 0.0f ? a : b]++;
        }
    }
    int e = 0, f = -1;
    for (int c = 1; c < 10; c++)
        if (skor[c] > skor[e]) e = c;
    for (int c = 0; c < 10; c++)
        if (c != e && (f < 0 || skor[c] > skor[f])) f = c;
    cik->rakam = e; /* eşitlikte küçük rakam */
    cik->pay = (int32_t)((uint32_t)skor[e] - (uint32_t)skor[f]);
}
