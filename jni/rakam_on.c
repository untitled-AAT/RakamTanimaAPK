/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 A. Akif T.
 * MNIST el yazısı rakam veritabanından (LeCun, Cortes, Burges) türetilen modeller için yazıldı; bkz. MNIST dosyası. */
/* Ham kamera/dokunmatik görüntüsünü MNIST biçimine getirir:
 * mürekkep yönü -> yerel zemin çıkarma -> eşik -> küçük lekeleri atma -> 20 piksele ölçekleme -> kontrast germe ->
 * kütle merkezine göre ortalama. Yalnız tamsayı. Yığın kullanımı ~1,7 KB; çalışma belleği RAKAM_ON_RAM(w, h). */
#include "rakam.h"
#include <stddef.h>
/* Zemin parlaklığı en çok 16 x 16 karoda ölçülür */
#define KN 16 /* zemin ızgarası en çok 16x16 */

/* Otsu eşiği: histogramı iki kümeye ayıran, kümeler arası farkı en büyük yapan değer. fark: iki küme ortalamasının
 * uzaklığı */
static int otsu(const uint16_t *h, uint32_t n, int *fark) { /* 64 kutulu histogram (değer/4) */
    uint32_t top = 0, sa = 0, wa = 0, en = 0;
    int i, e = 0, ilk = 0;
    *fark = 0;
    for (i = 0; i < 64; i++) top += (uint32_t)i * h[i];
    for (i = 0; i < 63; i++) {
        wa += h[i];
        sa += (uint32_t)i * h[i];
        if (!wa || wa == n) continue;
        {
            const int32_t ma = (int32_t)((sa << 6) / wa), mb = (int32_t)(((top - sa) << 6) / (n - wa)),
                          d = mb - ma; /* ortalamalar 1/64 kutu */
            const uint32_t k = (uint32_t)(((wa << 10) / n) * (((n - wa) << 10) / n)) >> 10,
                           v = k * (uint32_t)((d >> 2) * (d >> 2) >> 8);
            if (v > en) {
                en = v;
                e = ilk = i;
                *fark = (int)(d >> 4);
            } else if (v == en && en)
                e = i;
        }
    }
    return ((ilk + e) / 2) * 4 + 4;
}

/* Bağlı parça numarasının kökünü bulur (birleşen parçalar birbirini gösterir) */
static int kok(uint8_t *a, int i) {
    while (a[i] != i) i = a[i];
    return i;
}

/* Bütün adımlar. zorla: -1 ise mürekkep yönünü kendisi bulur, 0/1 ise verilen yönü kullanır. d: temizlenmiş
 * görüntü, et: bağlı parça numaraları */
static int isle(const uint8_t *g, int w, int h, int adim, uint8_t *cik, void *ram, RakamOnBilgi *bl, int zorla) {
    uint8_t *d = (uint8_t *)ram, *et = d + (uint32_t)w * h;
    uint16_t hs[256];
    uint8_t zem[KN * KN], satir[2][160], ata[256];
    uint32_t n = (uint32_t)w * h;
    int x, y, i, j, esik, fark, ters, ad, nx, ny, say = 0;
    /* 1) mürekkep koyu mu? Kenar piksellerinin çoğunluğu zemindir. */
    for (i = 0; i < 64; i++) hs[i] = 0;
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) hs[g[y * adim + x] >> 2]++;
    esik = otsu(hs, n, &fark);
    for (x = 0, i = 0; x < w; x++) i += (g[x] >= esik) + (g[(h - 1) * adim + x] >= esik);
    for (y = 0; y < h; y++) i += (g[y * adim] >= esik) + (g[y * adim + w - 1] >= esik);
    ters = zorla < 0 ? i > w + h : zorla;
    bl->koyu_murekkep = (uint8_t)ters;
    /* 2) her karoda zemin: karonun %30'luk dilimi (rakam karonun çoğunu kaplamaz) */
    ad = (w < h ? w : h) / 4;
    if (ad < 10) ad = 10;
    if ((w + ad - 1) / ad > KN) ad = (w + KN - 1) / KN;
    if ((h + ad - 1) / ad > KN) ad = (h + KN - 1) / KN;
    nx = (w + ad - 1) / ad;
    ny = (h + ad - 1) / ad;
    for (j = 0; j < ny; j++)
        for (i = 0; i < nx; i++) {
            const int y1 = (j + 1) * ad < h ? (j + 1) * ad : h, x1 = (i + 1) * ad < w ? (i + 1) * ad : w;
            int k, t, top = 0;
            for (k = 0; k < 64; k++) hs[k] = 0;
            for (y = j * ad; y < y1; y++)
                for (x = i * ad; x < x1; x++) {
                    const int v = g[y * adim + x];
                    hs[(ters ? 255 - v : v) >> 2]++;
                    top++;
                }
            for (k = 0, t = 0; k < 63; k++) {
                t += hs[k];
                if (t * 10 >= top * 3) break;
            }
            zem[j * KN + i] = (uint8_t)(k * 4 + 2);
        }
    /* 2b) kalın yazının tamamen kapladığı karo zemin sanılmasın: aydınlatma yumuşak değişir, karo iki yanının
     * doğrusal ara değerini 10'dan fazla aşamaz */
    for (i = 0; i < 2; i++)
        for (y = 0; y < ny; y++)
            for (x = 0; x < nx; x++) {
                uint8_t *q = zem + y * KN + x;
                const int o = i ? y : x, m = i ? ny : nx, a = i ? KN : 1;
                int l, r;
                for (l = 1; l <= o; l++)
                    for (r = 1; o + r < m; r++) {
                        const int v = (q[-l * a] * r + q[r * a] * l) / (l + r) + 10;
                        if (v < *q) *q = (uint8_t)v;
                    }
            }
    /* 3) zemini çift doğrusal ara değerle çıkar, 3x3 ortalamayla gürültüyü bastır */
    for (y = 0; y < h; y++) {
        int fy = (2 * y + 1 - ad) * 128 / ad, jy;
        if (fy < 0) fy = 0;
        jy = fy >> 8;
        if (jy > ny - 2) {
            jy = ny - 2;
            fy = 256 * (ny - 1);
        }
        fy -= jy * 256;
        for (x = 0; x < w; x++) {
            int fx = (2 * x + 1 - ad) * 128 / ad, jx, v, z;
            if (fx < 0) fx = 0;
            jx = fx >> 8;
            if (jx > nx - 2) {
                jx = nx - 2;
                fx = 256 * (nx - 1);
            }
            fx -= jx * 256;
            {
                const uint8_t *q = zem + jy * KN + jx;
                z = ((q[0] * (256 - fx) + q[1] * fx) * (256 - fy) + (q[KN] * (256 - fx) + q[KN + 1] * fx) * fy +
                     32768) >>
                    16;
            }
            v = g[y * adim + x];
            v = (ters ? 255 - v : v) - z;
            d[y * w + x] = (uint8_t)(v < 0 ? 0 : v);
        }
    }
    for (y = 0; y < h; y++) {
        uint8_t *o = satir[y & 1], *b = d + (uint32_t)y * w;
        const uint8_t *u = y ? satir[(y & 1) ^ 1] : b, *a = y + 1 < h ? b + w : b;
        for (x = 0; x < w; x++) o[x] = b[x];
        for (x = 0; x < w; x++) {
            const int l = x ? x - 1 : x, r = x + 1 < w ? x + 1 : x;
            b[x] =
                (uint8_t)((u[l] + 2 * u[x] + u[r] + 2 * (o[l] + 2 * o[x] + o[r]) + a[l] + 2 * a[x] + a[r] + 8) >> 4);
        }
    }
    /* 4) eşik */
    for (i = 0; i < 64; i++) hs[i] = 0;
    for (n = 0; n < (uint32_t)w * h; n++) hs[d[n] >> 2]++;
    esik = otsu(hs, n, &fark);
    if (fark < 18) {
        uint32_t t = 0;
        for (i = 63; i > 0 && (t += hs[i]) * 200 < n; i--);
        if (i >= 8) {
            fark = i * 4;
            esik = i * 2;
        }
    } /* çok küçük rakamda Otsu zemini böler: en parlak %0,5'e bak */
    bl->esik = (uint8_t)esik;
    bl->kontrast = (uint8_t)(fark > 255 ? 255 : fark);
    if (fark < 18) return RAKAM_BOS;
    /* 5) bağlı parçalar (8 komşuluk) */
    ata[0] = 0;
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            const uint32_t p = (uint32_t)y * w + x;
            int e = 0, k;
            if (d[p] >= esik) {
                const int ks[4] = {x ? et[p - 1] : 0, y && x ? et[p - w - 1] : 0, y ? et[p - w] : 0,
                                   y && x + 1 < w ? et[p - w + 1] : 0};
                for (k = 0; k < 4; k++)
                    if (ks[k]) {
                        const int r = kok(ata, ks[k]);
                        if (!e)
                            e = r;
                        else if (r != e) {
                            if (r < e) {
                                ata[e] = (uint8_t)r;
                                e = r;
                            } else
                                ata[r] = (uint8_t)e;
                        }
                    }
                if (!e) {
                    if (say == 255) return RAKAM_KARMASIK;
                    e = ++say;
                    ata[e] = (uint8_t)e;
                }
            }
            et[p] = (uint8_t)e;
        }
    for (i = 0; i <= say; i++) hs[i] = 0;
    for (n = 0; n < (uint32_t)w * h; n++)
        if (et[n]) {
            et[n] = (uint8_t)kok(ata, et[n]);
            hs[et[n]]++;
        }
    for (i = 1, j = 0; i <= say; i++)
        if (hs[i] > j) j = hs[i];
    {
        const int alt = j / 14 > 5 ? j / 14 : 5;
        int x0 = w, y0 = h, x1 = -1, y1 = -1, dw, dh, bw, bh, en = 0, pk = 0;
        uint8_t kare[20 * 20];
        uint32_t t = 0, tx = 0, ty = 0;
        if (j < 8) return RAKAM_BOS;
        for (i = 1, bl->parca = 0; i <= say; i++)
            if (hs[i] >= alt) bl->parca++;
        for (y = 0; y < h; y++)
            for (x = 0; x < w; x++) {
                const int e = et[(uint32_t)y * w + x];
                if (e && hs[e] >= alt) {
                    if (x < x0) x0 = x;
                    if (x > x1) x1 = x;
                    if (y < y0) y0 = y;
                    if (y > y1) y1 = y;
                }
            }
        bl->x0 = (int16_t)x0;
        bl->y0 = (int16_t)y0;
        bl->x1 = (int16_t)x1;
        bl->y1 = (int16_t)y1;
        bw = x1 - x0 + 1;
        bh = y1 - y0 + 1;
        en = bw > bh ? bw : bh;
        dw = (bw * 20 + en / 2) / en;
        dh = (bh * 20 + en / 2) / en;
        if (dw < 1) dw = 1;
        if (dh < 1) dh = 1;
        /* 6) 20'lik kutuya ölçekle: hedef piksel başına 3x3 alt örnek, çift doğrusal */
        for (y = 0; y < dh; y++)
            for (x = 0; x < dw; x++) {
                int a, c, s = 0;
                for (a = 0; a < 3; a++)
                    for (c = 0; c < 3; c++) {
                        int sy = ((6 * y + 2 * a + 1) * bh * 128) / (3 * dh) - 128,
                            sx = ((6 * x + 2 * c + 1) * bw * 128) / (3 * dw) - 128, k, v = 0;
                        const int iy = sy >> 8, ix = sx >> 8, fy = sy & 255, fx = sx & 255;
                        for (k = 0; k < 4; k++) {
                            const int qy = y0 + iy + (k >> 1), qx = x0 + ix + (k & 1),
                                      ag = ((k >> 1) ? fy : 256 - fy) * ((k & 1) ? fx : 256 - fx);
                            int q;
                            if (qy < 0 || qy >= h || qx < 0 || qx >= w) continue;
                            q = et[(uint32_t)qy * w + qx];
                            if (q && hs[q] < alt) continue;
                            q = d[(uint32_t)qy * w + qx] - esik / 2;
                            if (q > 0) v += (q * (ag >> 4)) >> 4;
                        }
                        s += v >> 8;
                    }
                s /= 9;
                kare[y * 20 + x] = (uint8_t)(s > 255 ? 255 : s);
                if (s > pk) pk = s;
            }
        if (pk < 4) return RAKAM_BOS;
        /* 7) kontrastı ger, kütle merkezini (14,14)'e taşı */
        for (y = 0; y < dh; y++)
            for (x = 0; x < dw; x++) {
                int v = kare[y * 20 + x] * 320 / pk;
                if (v > 255) v = 255;
                kare[y * 20 + x] = (uint8_t)v;
                t += v;
                tx += (uint32_t)v * x;
                ty += (uint32_t)v * y;
            }
        {
            int ox = 14 - (int)((tx + t / 2) / t), oy = 14 - (int)((ty + t / 2) / t);
            if (ox < 0) ox = 0;
            if (oy < 0) oy = 0;
            if (ox + dw > 28) ox = 28 - dw;
            if (oy + dh > 28) oy = 28 - dh;
            for (i = 0; i < 784; i++) cik[i] = 0;
            for (y = 0; y < dh; y++)
                for (x = 0; x < dw; x++) cik[(oy + y) * 28 + ox + x] = kare[y * 20 + x];
        }
    }
    return 0;
}

int rakam_on(const uint8_t *g, int w, int h, int adim, uint8_t *cik, void *ram, RakamOnBilgi *bl) {
    RakamOnBilgi yb;
    int r;
    if (!bl) bl = &yb;
    if (w < 12 || h < 12 || w > 160 || h > 160) return RAKAM_KARMASIK;
    r = isle(g, w, h, adim, cik, ram, bl, -1);
    return r == RAKAM_BOS ? isle(g, w, h, adim, cik, ram, bl, !bl->koyu_murekkep)
                          : r; /* eğik ışıkta yön yanlış seçilmiş olabilir: ters yönü de dene */
}
