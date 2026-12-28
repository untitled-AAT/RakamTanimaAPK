/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 A. Akif T.
 * CPU çıkarımı. Ağlar: projenin rakam.c dosyası değiştirilmeden. SVM: c/svm_cikarim.c'nin tablo işaretçili hâli
 * (aynı işlem sırası; uzaklık ayrı adım olduğu için Vulkan aynı karar kodunu kullanır). */
#include <stdlib.h>
#include <string.h>
#include "core.h"

int svm_izdusum(const Svm *m, const uint8_t *g, int8_t *z) {
    int32_t top[MAX_K];
    for (int r = 0; r < m->k; r++) top[r] = 0;
    for (int i = 0; i < 784; i++) {
        int32_t x = g[i];
        if (!x) continue;
        for (int r = 0; r < m->k; r++) top[r] += x * m->pca[r * 784 + i];
    }
    for (int r = 0; r < m->k; r++) {
        float v = (float)top[r] * m->carpan[r] - m->kayma[r];
        v += v >= 0.0f ? 0.5f : -0.5f;
        z[r] = (int8_t)(v > 127.0f ? 127.0f : v < -127.0f ? -127.0f : v);
    }
    return 0;
}

static float tanh_oku(const Svm *m, float u) {
    float x = (u + 8.0f) * (float)(m->ntanh - 1) / 16.0f;
    if (!(x > 0.0f)) return -1.0f;
    if (x >= (float)(m->ntanh - 1)) return 1.0f;
    int i = (int)x;
    return m->tanh[i] + (m->tanh[i + 1] - m->tanh[i]) * (x - (float)i);
}

void svm_karar(const Svm *m, const int32_t *uz, Sonuc *s) {
    float t[10][9];
    int en = 0, ikinci = -1;
    memset(t, 0, sizeof t);
    memset(s->skor, 0, sizeof s->skor);
    for (int c = 0; c < 10; c++)
        for (int i = m->bas[c]; i < m->bas[c + 1]; i++) {
            int32_t d = uz[i];
            float k;
            if (m->kaba) { /* RBF: d = kare uzaklık */
                if (d < 0 || (d >> m->kay) >= m->nkaba) continue;
                k = m->kaba[d >> m->kay] * m->ince[d & ((1 << m->kay) - 1)];
            } else { /* d = iç çarpım */
                k = m->olcek * (float)d + m->sabit;
                k = m->sigmoid ? tanh_oku(m, k) : k * k * k;
            }
            const int16_t *w = &m->coef[(size_t)i * 9];
            for (int j = 0; j < 9; j++) t[c][j] += k * (float)w[j];
        }
    for (int a = 0, p = 0; a < 10; a++)
        for (int b = a + 1; b < 10; b++, p++) s->skor[t[a][b - 1] + t[b][a] - m->rho[p] > 0.0f ? a : b]++;
    for (int c = 1; c < 10; c++)
        if (s->skor[c] > s->skor[en]) en = c;
    for (int c = 0; c < 10; c++)
        if (c != en && (ikinci < 0 || s->skor[c] > s->skor[ikinci])) ikinci = c;
    s->rakam = en;
    s->pay = s->skor[en] - s->skor[ikinci];
}

/* rakam_sinifla'nın son adımı (Vulkan yolu için): ham son katman toplamlarından karar */
void ag_bitir(const Model *m, const int32_t *ham, Sonuc *s) {
    int32_t yok = -1073741824;
    for (int c = 0; c < 10; c++) s->skor[c] = m->ag.anlam ? -1073741824 : ham[c];
    if (m->ag.anlam)
        for (int c = 0; c < m->son_n; c++) {
            int d = m->ag.anlam[c];
            int32_t *h = d < 10 ? &s->skor[d] : &yok;
            if (ham[c] > *h) *h = ham[c];
        }
    int e = 0, f = -1;
    for (int c = 1; c < 10; c++)
        if (s->skor[c] > s->skor[e]) e = c;
    for (int c = 0; c < 10; c++)
        if (c != e && (f < 0 || s->skor[c] > s->skor[f])) f = c;
    s->pay = (int32_t)((uint32_t)s->skor[e] - (uint32_t)s->skor[f]);
    s->rakam = (yok >= s->skor[e] || s->pay < m->ag.red_esik) ? -1 : e;
}

static void oydan_karar(Sonuc *s) {
    int e = 0, f = -1;
    for (int c = 1; c < 10; c++)
        if (s->skor[c] > s->skor[e]) e = c;
    for (int c = 0; c < 10; c++)
        if (c != e && (f < 0 || s->skor[c] > s->skor[f])) f = c;
    s->rakam = e;
    s->pay = s->skor[e] - s->skor[f];
}

/* doğrusal / 2. derece polinom: özgün svm_acik_tani ile aynı işlem sırası */
static int acik_tani(const Acik *m, const uint8_t *g, Sonuc *s) {
    int32_t top[128];
    int16_t z[128];
    int16_t *q = malloc((size_t)m->terim * sizeof *q);
    if (!q) return -1;
    for (int r = 0; r < m->k; r++) top[r] = 0;
    for (int i = 0; i < 784; i++) {
        const int32_t x = g[i];
        if (!x) continue;
        for (int r = 0; r < m->k; r++) top[r] += x * m->pca[r * 784 + i];
    }
    for (int r = 0; r < m->k; r++) {
        float v = (float)top[r] * m->carpan[r] - m->kayma[r];
        v += v >= 0.0f ? 0.5f : -0.5f;
        z[r] = (int16_t)(v > 2047.0f ? 2047.0f : v < -2047.0f ? -2047.0f : v);
    }
    int t = 0;
    if (m->ikinci)
        for (int i = 0; i < m->k; i++)
            for (int j = i; j < m->k; j++, t++)
                q[t] = (int16_t)((((int32_t)z[i] * z[j]) / 128 * (int32_t)m->carp[t]) / 131072);
    for (int i = 0; i < m->k; i++, t++) q[t] = (int16_t)(((int32_t)z[i] * 16 * (int32_t)m->carp[t]) / 131072);
    memset(s->skor, 0, sizeof s->skor);
    for (int a = 0, p = 0; a < 10; a++)
        for (int b = a + 1; b < 10; b++, p++) {
            const int8_t *w = &m->w[(size_t)p * m->terim];
            uint32_t top2 = 0; /* güvenilmez dosyada taşma tanımsız davranış olmasın */
            for (t = 0; t < m->terim; t++) top2 += (uint32_t)((int32_t)w[t] * q[t]);
            s->skor[(int32_t)top2 > m->esik[p] ? a : b]++;
        }
    free(q);
    oydan_karar(s);
    return 0;
}

static void orman_tani(const Orman *o, const uint8_t *g, Sonuc *s) {
    uint32_t top[10] = {0};
    for (int t = 0; t < o->agac; t++) {
        const uint32_t *d = &o->dugum[o->kok[t]];
        while ((*d >> 22) != 1023u) d += (*d & 0x3FFFu) + (g[*d >> 22] > ((*d >> 14) & 255u));
        const uint16_t *y = &o->yaprak[10u * (*d & 0x3FFFFFu)];
        for (int c = 0; c < 10; c++) top[c] += y[c];
    }
    for (int c = 0; c < 10; c++) s->skor[c] = (int32_t)top[c];
    oydan_karar(s);
}

int motor_cpu(const Model *m, const uint8_t *g, Sonuc *s) {
    if (m->tur == T_SON) {
        son_calistir(m, g, s);
        return 0;
    }
    if (m->tur == T_ACIK) return acik_tani(&m->acik, g, s);
    if (m->tur == T_ORMAN) {
        orman_tani(&m->orman, g, s);
    } else if (m->tur == T_SVM || m->tur == T_CEKIRDEK) {
        const Svm *v = &m->svm;
        int8_t z[MAX_K];
        int32_t *uz = malloc((size_t)v->nsv * sizeof *uz);
        if (!uz) return -1;
        svm_izdusum(v, g, z);
        for (int i = 0; i < v->nsv; i++) {
            const int8_t *sv = &v->sv[(size_t)i * v->k];
            int32_t d = 0;
            if (m->tur == T_CEKIRDEK)
                for (int r = 0; r < v->k; r++) d += (int32_t)z[r] * sv[r];
            else
                for (int r = 0; r < v->k; r++) {
                    int32_t f = (int32_t)z[r] - sv[r];
                    d += f * f;
                }
            uz[i] = d;
        }
        svm_karar(v, uz, s);
        free(uz);
    } else {
        RakamSonuc r;
        void *ram = malloc(m->ag_ram);
        if (!ram) return -1;
        int k = rakam_sinifla(&m->ag, g, ram, &r);
        free(ram);
        s->rakam = k;
        s->pay = r.pay;
        memcpy(s->skor, r.skor, sizeof s->skor);
    }
    return 0;
}
