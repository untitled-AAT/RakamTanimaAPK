/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 A. Akif T.
 * MNIST el yazısı rakam veritabanından (LeCun, Cortes, Burges) türetilen modeller için yazıldı; bkz. MNIST dosyası. */
/* Rakam tanıma: tümüyle tamsayı, malloc/libc/float yok. C99; GCC 6.4 (Ameba-D asdk) ile de derlenir. */
#ifndef RAKAM_H
#define RAKAM_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Sıcak fonksiyonları SRAM'e koymak için (Ameba-D):  -DRAKAM_RAM_KOD='__attribute__((section(".image2.ram.text")))'
 */
#ifndef RAKAM_RAM_KOD
#define RAKAM_RAM_KOD
#endif

/* ---- ağ ---- */
enum { RK_EVRISIM = 0, RK_TAM = 1, RK_TAM_SEYREK = 2 };

typedef struct {
    uint8_t tur, H;
    uint16_t gir, cik; /* evrişimde kanal sayıları, H = giriş kenarı; tam bağlıda uzunluklar */
    const int8_t *w;
    const int32_t *b; /* evrişim [cik][9*gir], tam [cik][gir], seyrek [gir][cik] */
    const int32_t *tavan;
    const uint16_t *carp;
    const uint8_t *k1, *k2; /* çıkış ölçeği; son katmanda NULL */
} RakamKatman;

typedef struct {
    uint8_t n;
    const RakamKatman *kat;
    uint32_t ram;
    int32_t red_esik;
    const char *ad;
    const uint8_t *anlam; /* alt sınıf -> rakam (0-9) ya da RAKAM_YOK_SAY; NULL: son katman doğrudan 10 rakam */
} RakamModel;

#define RAKAM_YOK_SAY 255 /* bu alt sınıf kazanırsa sonuç RAKAM_EMIN_DEGIL (örnek: üstü çizili sıfırı kabul etme) */

typedef struct {
    int8_t rakam, ikinci;
    int32_t pay;
    int32_t skor[10];
} RakamSonuc;

#define RAKAM_EMIN_DEGIL (-1)
#define RAKAM_BOS (-2)      /* görüntüde rakam yok ya da kontrast çok düşük */
#define RAKAM_KARMASIK (-3) /* çok fazla leke/parça */
/* g: 28x28, 0 zemin, 255 mürekkep. ram: model->ram bayt, 4'e hizalı. Dönüş: 0-9 ya da RAKAM_EMIN_DEGIL. */
int rakam_sinifla(const RakamModel *m, const uint8_t *g, void *ram, RakamSonuc *s);

int rakam_dsp(void); /* 1: SMLAD yolu derlendi, 0: düz C */
uint32_t rakam_rama_al(const RakamModel *m, RakamModel *y, RakamKatman *kat, void *ram, uint32_t boy);

/* ---- ön işleme: ham gri görüntü (en çok 160x160) -> MNIST biçimli 28x28 ---- */
typedef struct {
    uint8_t koyu_murekkep, esik, kontrast, parca;
    int16_t x0, y0, x1, y1;
} RakamOnBilgi;

#define RAKAM_ON_RAM(w, h) (2u * (uint32_t)(w) * (uint32_t)(h))
int rakam_on(const uint8_t *g, int w, int h, int adim, uint8_t *cik28, void *ram,
             RakamOnBilgi *bilgi); /* 0 = tamam */
#ifdef __cplusplus
}
#endif
#endif
