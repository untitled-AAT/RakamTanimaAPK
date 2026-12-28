/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 A. Akif T.
 * MNIST el yazısı rakam veritabanından (LeCun, Cortes, Burges) türetilen modeller için yazıldı; bkz. MNIST dosyası. */
/* Karttaki ağ çıkarımı: int8 ağırlık, uint8 ara değer, int32 toplam. malloc, standart kitaplık ve kayan nokta yok.
 *
 * Akış (rakam_sinifla): katmanlar sırayla çalışır; her katman girdisini bir ara bellek alanından okur, çıktısını
 * diğerine yazar (iki alan dönüşümlü kullanılır). Son katmanın toplamları doğrudan on rakamın skorudur.
 * Hız: çekirdekte DSP varsa tek komutta iki çarp-topla (SMLAD), yoksa düz C. İki yol da bit düzeyinde aynı sonucu
 * verir. */
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O2") /* SDK -Os ile derler; sıcak döngüler için O2 */
#endif
#include "rakam.h"
#include <stddef.h>

/* ---- hızlı iç çarpım: uint8 etkinleşim x int8 ağırlık ---- */
#if defined(__ARM_FEATURE_DSP) && !defined(RAKAM_DSP_YOK)
/* Hizalı olmayan adresten 4 bayt okuma; KM4 (v8-M Main) bunu donanımda yapabilir */
#define DSP 1

typedef struct {
    uint32_t v;
} __attribute__((packed, may_alias)) Hizasiz; /* KM4 (v8-M Main) hizasız ldr yapabilir */

static inline uint32_t yukle(const void *p) { return ((const Hizasiz *)p)->v; }

/* 4 baytlık sözcüğü iki 16 bitlik sayıya açar. sx: işaretli (ağırlık), ux: işaretsiz (ara değer); 0: çift, 1: tek
 * numaralı baytlar */
static inline uint32_t sx0(uint32_t a) {
    uint32_t r;
    __asm__("sxtb16 %0, %1" : "=r"(r) : "r"(a));
    return r;
}

static inline uint32_t sx1(uint32_t a) {
    uint32_t r;
    __asm__("sxtb16 %0, %1, ror #8" : "=r"(r) : "r"(a));
    return r;
}

static inline uint32_t ux0(uint32_t a) {
    uint32_t r;
    __asm__("uxtb16 %0, %1" : "=r"(r) : "r"(a));
    return r;
}

static inline uint32_t ux1(uint32_t a) {
    uint32_t r;
    __asm__("uxtb16 %0, %1, ror #8" : "=r"(r) : "r"(a));
    return r;
}

/* c + a.alt·b.alt + a.üst·b.üst  (tek komut) */
static inline int32_t mla2(uint32_t a, uint32_t b, int32_t c) {
    int32_t r;
    __asm__("smlad %0, %1, %2, %3" : "=r"(r) : "r"(a), "r"(b), "r"(c));
    return r;
}
#endif

/* İç çarpım: a + toplam x[i]·w[i] */
static inline int32_t nokta(const uint8_t *x, const int8_t *w, int n, int32_t a) {
#ifdef DSP
    const uint8_t *son = x + (n & ~3);
    while (x != son) {
        const uint32_t p = yukle(x), q = yukle(w);
        x += 4;
        w += 4;
        a = mla2(ux0(p), sx0(q), a);
        a = mla2(ux1(p), sx1(q), a);
    }
    n &= 3;
#else
    for (; n >= 4; n -= 4, x += 4, w += 4) a += x[0] * w[0] + x[1] * w[1] + x[2] * w[2] + x[3] * w[3];
#endif
    while (n-- > 0) a += *x++ * *w++;
    return a;
}

/* iki süzgeç birlikte: girişin açılması paylaşılır */
static inline void nokta2(const uint8_t *x, const int8_t *w, int adim, int n, int32_t *a) {
    int32_t a0 = a[0], a1 = a[1];
    const int8_t *v = w + adim;
#ifdef DSP
    const uint8_t *son = x + (n & ~3);
    while (x != son) {
        const uint32_t p = yukle(x), q = yukle(w), z = yukle(v), p0 = ux0(p), p1 = ux1(p);
        x += 4;
        w += 4;
        v += 4;
        a0 = mla2(p0, sx0(q), a0);
        a1 = mla2(p0, sx0(z), a1);
        a0 = mla2(p1, sx1(q), a0);
        a1 = mla2(p1, sx1(z), a1);
    }
    n &= 3;
#endif
    while (n-- > 0) {
        const int t = *x++;
        a0 += t * *w++;
        a1 += t * *v++;
    }
    a[0] = a0;
    a[1] = a1;
}

/* a += x1*w1 + x2*w2 (seyrek ilk katman) */
RAKAM_RAM_KOD static void ekle2(int32_t *a, const int8_t *w1, const int8_t *w2, int x1, int x2, int n) {
#ifdef DSP
    const uint32_t x = (uint32_t)x1 | (uint32_t)x2 << 16;
    for (; n >= 4; n -= 4, a += 4, w1 += 4, w2 += 4) {
        uint32_t p = yukle(w1), q = yukle(w2), l0 = sx0(p), l1 = sx1(p), h0 = sx0(q), h1 = sx1(q);
        a[0] = mla2(x, (l0 & 0xffffu) | h0 << 16, a[0]);
        a[2] = mla2(x, l0 >> 16 | (h0 & 0xffff0000u), a[2]);
        a[1] = mla2(x, (l1 & 0xffffu) | h1 << 16, a[1]);
        a[3] = mla2(x, l1 >> 16 | (h1 & 0xffff0000u), a[3]);
    }
#endif
    while (n-- > 0) *a++ += x1 * *w1++ + x2 * *w2++;
}

static inline uint8_t olcekle(const RakamKatman *k, int c,
                              int32_t a) { /* ReLU + 8 bite indirme, yalnız 32 bit çarpma */
    if (a <= 0) return 0;
    if (a >= k->tavan[c]) return 255;
    {
        const unsigned s = k->k1[c], t = k->k2[c];
        return (uint8_t)(((((uint32_t)a + ((1u << s) >> 1)) >> s) * k->carp[c] + ((1u << t) >> 1)) >> t);
    }
}

/* memcpy ve memset yerine: standart kitaplığa bağımlılık olmasın */
static void kopya(uint8_t *h, const uint8_t *k, int n) {
    while (n-- > 0) *h++ = *k++;
}

static void sifir(uint8_t *h, int n) {
    while (n-- > 0) *h++ = 0;
}

/* 3x3 evrişim (kenar 0) + ReLU + 2x2 en büyük havuzlama; giriş ve çıkış HWC. gecici: 2 satır + bir yama.
 * İç bölgede üç giriş satırı yerinde okunur; yama yalnız kenarda ve az kanallı ilk katmanda kopyalanır. */
RAKAM_RAM_KOD static void evrisim(const RakamKatman *k, const uint8_t *x, uint8_t *y, uint8_t *gecici) {
    const int H = k->H, g = k->gir, o = k->cik, h = H / 2, ss = 3 * g;
    uint8_t *yama = gecici + 2 * H * o;
    const int32_t *yan = k->b;
    int py, r, u, i, c;
    /* Her turda iki çıktı satırı hesaplanır, hemen havuzlanıp tek satıra iner: bütün evrişim çıktısını saklamak
     * gerekmez. */
    for (py = 0; py < h; py++) {
        for (r = 0; r < 2; r++)
            for (u = 0; u < 2 * h; u++) {
                const int s0 = 2 * py + r - 1;
                uint8_t *cik = gecici + (r * H + u) * o;
                const int8_t *w = k->w;
                /* İç bölge: 3x3 yama üç satır parçası olarak girişten doğrudan okunur; süzgeçler ikişer ikişer
                 * işlenir. */
                if (g >= 4 && s0 >= 0 && s0 + 2 < H && u > 0 && u < H - 1) {
                    const uint8_t *a0 = x + (s0 * H + u - 1) * g, *a1 = a0 + H * g, *a2 = a1 + H * g;
                    for (c = 0; c + 1 < o; c += 2, w += 6 * ss) {
                        int32_t a[2];
                        a[0] = yan[c];
                        a[1] = yan[c + 1];
                        nokta2(a0, w, 3 * ss, ss, a);
                        nokta2(a1, w + ss, 3 * ss, ss, a);
                        nokta2(a2, w + 2 * ss, 3 * ss, ss, a);
                        cik[c] = olcekle(k, c, a[0]);
                        cik[c + 1] = olcekle(k, c + 1, a[1]);
                    }
                    if (c < o)
                        cik[c] =
                            olcekle(k, c, nokta(a2, w + 2 * ss, ss, nokta(a1, w + ss, ss, nokta(a0, w, ss, yan[c]))));
                    continue;
                }
                {
                    /* Kenar: görüntü dışında kalan yerler sıfırla doldurularak yama kurulur. */
                    uint8_t *p = yama;
                    for (i = 0; i < 3; i++, p += ss) {
                        const int s = s0 + i;
                        if (s < 0 || s >= H)
                            sifir(p, ss);
                        else if (u > 0 && u < H - 1)
                            kopya(p, x + (s * H + u - 1) * g, ss);
                        else if (u == 0) {
                            sifir(p, g);
                            kopya(p + g, x + s * H * g, 2 * g);
                        } else {
                            kopya(p, x + (s * H + u - 1) * g, 2 * g);
                            sifir(p + 2 * g, g);
                        }
                    }
                }
                if (g == 1) { /* ilk katman: boş zemin yamaları atlanır (MNIST'te çoğunluk) */
                    for (i = 0, c = 0; i < 9; i++) c |= yama[i];
                    if (!c) {
                        for (c = 0; c < o; c++) cik[c] = olcekle(k, c, yan[c]);
                        continue;
                    }
                }
                for (c = 0; c + 1 < o; c += 2, w += 6 * ss) {
                    int32_t a[2];
                    a[0] = yan[c];
                    a[1] = yan[c + 1];
                    nokta2(yama, w, 3 * ss, 3 * ss, a);
                    cik[c] = olcekle(k, c, a[0]);
                    cik[c + 1] = olcekle(k, c + 1, a[1]);
                }
                if (c < o) cik[c] = olcekle(k, c, nokta(yama, w, 3 * ss, yan[c]));
            }
        /* Havuzlama: iki satırdaki 2x2 karenin en büyüğü */
        for (u = 0; u < h; u++)
            for (c = 0; c < o; c++) {
                const uint8_t *a = gecici + 2 * u * o + c, *b = a + H * o;
                uint8_t m = a[0];
                if (a[o] > m) m = a[o];
                if (b[0] > m) m = b[0];
                if (b[o] > m) m = b[o];
                *y++ = m;
            }
    }
}

/* son katman: alt sınıf skoru kendi rakamının en büyüğüyle birleşir */
static void son_yaz(const RakamModel *m, RakamSonuc *s, int32_t *yok, int c, int32_t a) {
    if (!m->anlam)
        s->skor[c] = a;
    else {
        const uint8_t d = m->anlam[c];
        int32_t *h = d < 10 ? &s->skor[d] : yok;
        if (a > *h) *h = a;
    }
}

/* Bir görüntüyü sınıflandırır; ayrıntı için rakam.h */
int rakam_sinifla(const RakamModel *m, const uint8_t *g, void *ram, RakamSonuc *s) {
    uint8_t *taban = (uint8_t *)ram;
    const uint8_t *x = g;
    uint32_t s0 = 0;
    int i, j, c, yer = 0;
    RakamSonuc yerel;
    int32_t yok = -1073741824;
    if (!s) s = &yerel;
    if (m->anlam)
        for (c = 0; c < 10; c++) s->skor[c] = -1073741824;
    /* s0: iki ara alandan her birinin boyu (en büyük katman çıktısı) */
    for (i = 0; i + 1 < m->n; i++) {
        const RakamKatman *k = &m->kat[i];
        const uint32_t b = k->tur == RK_EVRISIM ? (uint32_t)(k->H / 2) * (k->H / 2) * k->cik : k->cik;
        if (b > s0) s0 = b;
    }
    s0 = (s0 + 3) & ~3u;
    for (i = 0; i < m->n; i++) {
        const RakamKatman *k = &m->kat[i];
        const int son = i + 1 == m->n;
        uint8_t *y = taban + yer * s0, *gec = taban + 2 * s0;
        if (k->tur == RK_EVRISIM)
            evrisim(k, x, y, gec);
        else if (k->tur == RK_TAM_SEYREK) { /* boş pikseller atlanır: hem işlem hem flash okuması azalır */
            /* İki dolu piksel birlikte işlenir (SMLAD); tek kalan piksel en sonda eklenir. */
            int32_t *a = (int32_t *)(void *)gec;
            int bek = -1;
            for (c = 0; c < k->cik; c++) a[c] = k->b[c];
            for (j = 0; j < k->gir; j++)
                if (x[j]) {
                    if (bek < 0)
                        bek = j;
                    else {
                        ekle2(a, k->w + (uint32_t)bek * k->cik, k->w + (uint32_t)j * k->cik, x[bek], x[j], k->cik);
                        bek = -1;
                    }
                }
            if (bek >= 0) ekle2(a, k->w + (uint32_t)bek * k->cik, k->w + (uint32_t)bek * k->cik, x[bek], 0, k->cik);
            for (c = 0; c < k->cik; c++) {
                if (son)
                    son_yaz(m, s, &yok, c, a[c]);
                else
                    y[c] = olcekle(k, c, a[c]);
            }
        } else
            for (c = 0; c < k->cik; c++) {
                const int32_t a = nokta(x, k->w + (uint32_t)c * k->gir, k->gir, k->b[c]);
                if (son)
                    son_yaz(m, s, &yok, c, a);
                else
                    y[c] = olcekle(k, c, a);
            }
        x = y;
        yer ^= 1;
    }
    {
        /* En yüksek iki skor ve aralarındaki pay */
        int e = 0, f = -1;
        for (c = 1; c < 10; c++)
            if (s->skor[c] > s->skor[e]) e = c;
        for (c = 0; c < 10; c++)
            if (c != e && (f < 0 || s->skor[c] > s->skor[f])) f = c;
        s->rakam = (int8_t)e;
        s->ikinci = (int8_t)f;
        s->pay = s->skor[e] - s->skor[f];
        if (yok >= s->skor[e]) return RAKAM_EMIN_DEGIL;
    }
    return s->pay < m->red_esik ? RAKAM_EMIN_DEGIL : s->rakam;
}

/* Hangi yolun derlendiğini sınama çıktısında göstermek için */
int rakam_dsp(void) {
#ifdef DSP
    return 1;
#else
    return 0;
#endif
}

/* Ağırlıkları SRAM'e kopyalar (flash önbellek kaçaklarının süreye etkisini ölçmek ya da yok etmek için). Dönüş:
 * kullanılan bayt, sığmazsa 0. */
uint32_t rakam_rama_al(const RakamModel *m, RakamModel *y, RakamKatman *kat, void *ram, uint32_t boy) {
    uint8_t *p = (uint8_t *)ram;
    uint32_t t = 0;
    int i;
    for (i = 0; i < m->n; i++) {
        const RakamKatman *k = &m->kat[i];
        const uint32_t n = (uint32_t)k->cik * k->gir * (k->tur == RK_EVRISIM ? 9u : 1u);
        if (t + n > boy) return 0;
        {
            uint32_t j;
            for (j = 0; j < n; j++) p[t + j] = (uint8_t)k->w[j];
        }
        kat[i] = *k;
        kat[i].w = (const int8_t *)(p + t);
        t += (n + 3) & ~3u;
    }
    *y = *m;
    y->kat = kat;
    return t;
}
