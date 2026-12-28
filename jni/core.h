/* SPDX-License-Identifier: MIT. Copyright (c) 2026 A. Akif T. */
#ifndef CORE_H
#define CORE_H
#include <stddef.h>
#include <stdint.h>
#include "rakam.h"

#define MAX_MODEL 96
#define MAX_KATMAN 8
#define MAX_K 256

/* T_SVM: RBF, T_CEKIRDEK: polinom3/sigmoid, T_ACIK: doğrusal/polinom2 (destek vektörsüz), T_ORMAN: rastgele orman */
enum { T_AG = 0, T_SVM = 1, T_CEKIRDEK = 2, T_ACIK = 3, T_ORMAN = 4, T_SON = 5 };
enum { SON_SIGMOID = 1, SON_ACIK = 2, SON_ORMAN = 3, SON_SOFTMAX = 4 }; /* RKM2 alt türleri */

typedef struct {
    int k, nsv, kay, nkaba;
    const uint16_t *bas;
    const uint8_t *ort;
    const int8_t *pca, *sv;
    const int16_t *coef;
    const float *carpan, *kayma, *rho, *ince, *kaba, *tanh;
    int sigmoid, ntanh;
    float olcek, sabit; /* çekirdek: olcek * (z·v) + sabit */
} Svm;

typedef struct {
    int k, ikinci, terim;
    const int8_t *pca, *w;
    const float *carpan, *kayma;
    const uint16_t *carp;
    const int32_t *esik;
} Acik;

typedef struct {
    int agac, ndugum, nyaprak;
    const uint32_t *kok, *dugum;
    const uint16_t *yaprak;
} Orman;

typedef struct {
    int alt, k, n, derece;
    float g, r;
    const uint16_t *bas, *piksel;
    const int8_t *pca, *sv;
    const int16_t *coef;
    const float *carpan, *kayma, *rho, *ince, *olcek, *W, *b;
    const int32_t *kok, *sag;
    const uint8_t *esik;
} Son;

typedef struct {
    char id[64], ad[64];
    int tur, etkin;
    size_t bayt;
    RakamModel ag;
    RakamKatman kat[MAX_KATMAN];
    uint32_t ag_ram;
    int son_n; /* son katmanın çıkış sayısı */
    Svm svm;
    Acik acik;
    Orman orman;
    Son son;
    void *bellek[96]; /* yüklenen tablolar */
    int nbellek;
    void *harita; /* ikili modelde eşlenen dosya */
    size_t nharita;
    void *vk; /* Vulkan kaynakları (tembel kurulur) */
} Model;

typedef struct {
    int rakam;          /* 0-9, -1 emin değil, -2 boş, -3 karmaşık */
    int32_t skor[10];   /* ağ: tamsayı skor; SVM: oy sayısı */
    int32_t pay;
} Sonuc;

/* model.c: metin .h dosyasından yükler. Hata: NULL ve err dolar. */
Model *model_yukle(const char *yol, const char *id, char *err, size_t errn);
void model_sil(Model *m);

/* son.c */
int son_kur(Model *m, const uint8_t *v, size_t n, char *err, size_t errn);
void son_calistir(const Model *m, const uint8_t *g, Sonuc *s);

/* motor.c */
int vk_uygun(const Model *m); /* bu aile Vulkan ile çalışabilir mi */
int motor_cpu(const Model *m, const uint8_t *g28, Sonuc *s); /* 0 = tamam */
int svm_izdusum(const Svm *m, const uint8_t *g, int8_t *z);
void svm_karar(const Svm *m, const int32_t *uzaklik, Sonuc *s);
void ag_bitir(const Model *m, const int32_t *ham, Sonuc *s);

/* vk.c */
int vk_hazir(void);
const char *vk_aygit(void);
int vk_calistir(Model *m, const uint8_t *g28, Sonuc *s); /* 0 = tamam */
void vk_model_birak(Model *m);

/* sunucu.c */
int sunucu_baslat(int port);
void sunucu_durdur(void);
void sunucu_adresler(const char *liste); /* satır satır sayısal IP */
void sunucu_sayfa(const char *html, size_t n);
void sunucu_ayar(int vulkan_sun, const char *anahtar);
int sunucu_model_ekle(const char *yol, const char *id, int etkin, char *err, size_t errn);
void sunucu_model_sil(const char *id);
void sunucu_model_etkin(const char *id, int etkin);
void sunucu_model_listesi(char *cik, size_t n);
void sunucu_gunluk(char *cik, size_t n);
void sunucu_durum(char *cik, size_t n);
void sunucu_yerel(const char *id, const uint8_t *g28, int on, int gpu, char *cik, size_t n);
#endif
