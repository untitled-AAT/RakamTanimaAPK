# SPDX-License-Identifier: MIT
# Copyright (c) 2026 A. Akif T.
"""MNIST_MINI'nin c_yaz.py çıktısı model .c dosyalarını uygulamanın biçimlerine çevirir (yalnız derleme zamanı).
Her model bilgisayarda küçük bir dökücüyle derlenir; yapılar oradan okunur.
  ağ, RBF ve poly3 SVM -> RKM1 (mevcut motor, Vulkan dahil);  diğerleri -> RKM2 (jni/son.c)
Kullanım: python3 -I donustur.py MNIST_MINI/c MODELLER_KLASORU CIKTI_KLASORU"""
import re, subprocess, sys, tempfile
from pathlib import Path
from paketle import paketle

DOKUCU = r'''
#include <stdio.h>
#include <stdlib.h>
#include "MODEL_DOSYASI"
#define DIZI(tip, ad, p, n, bicim) do { printf("static const %s %s[%ld] = {", tip, ad, (long)(n)); \
    for (long i_ = 0; i_ < (long)(n); i_++) printf(bicim "%s", (p)[i_], i_ + 1 < (long)(n) ? "," : ""); printf("};\n"); } while (0)
static void ikili(const void *p, size_t n) { static const char s[4]; fwrite(p, 1, n, stdout); fwrite(s, 1, -n & 3, stdout); }
static void bas(uint32_t tur, uint32_t a, uint32_t b, uint32_t c, float g, float r) {
    uint32_t h[4] = {tur, a, b, c}; float f[2] = {g, r};
    fwrite("RKM2", 1, 4, stdout); ikili(h, 16); ikili(f, 8);
}
int main(void) {
DOKUM
    return 0;
}
'''

AG = r'''
    const Ag *m = &AD_modeli; long son = m->kat[m->n - 1].cik; char a[32];
    for (int i = 0; i < m->n; i++) {
        const AgKatman *k = &m->kat[i];
        long nw = (k->tur == EVRISIM ? 9L : 1L) * k->gir * k->cik;
#define AL(alan, tip, n, bicim) sprintf(a, "t%d_" #alan, i); DIZI(tip, a, k->alan, n, bicim)
        AL(w, "int8_t", nw, "%d"); AL(b, "int32_t", k->cik, "%d");
        if (i + 1 < m->n) { AL(tavan, "int32_t", k->cik, "%d"); AL(carp, "uint16_t", k->cik, "%u");
                            AL(k1, "uint8_t", k->cik, "%u"); AL(k2, "uint8_t", k->cik, "%u"); }
    }
    if (son > 10) { printf("static const uint8_t anlam[%ld] = {", son);
        for (long c = 0; c < son; c++) printf("%ld%s", c % 10, c + 1 < son ? "," : ""); printf("};\n"); }
    printf("static const RakamKatman kat[%d] = {", m->n);
    for (int i = 0; i < m->n; i++) {
        const AgKatman *k = &m->kat[i];
        printf("{%s,%d,%d,%d,t%d_w,t%d_b,", k->tur == EVRISIM ? "RK_EVRISIM" : k->tur == TAM ? "RK_TAM" : "RK_TAM_SEYREK",
               k->H, k->gir, k->cik, i, i);
        if (i + 1 < m->n) printf("t%d_tavan,t%d_carp,t%d_k1,t%d_k2},", i, i, i, i); else printf("0,0,0,0},");
    }
    printf("};\nstatic const RakamModel model = {%d, kat, %u, ", m->n, m->ram);
    if (m->red_esik == -2147483647 - 1) printf("(-2147483647 - 1)"); else printf("%d", m->red_esik);
    printf(", \"BASLIK\", %s};\n", son > 10 ? "anlam" : "0");
'''

SVM = r'''
    const Svm *m = &AD_modeli; int k = m->k;
    if (m->tur == RBF || (m->tur == POLINOM && m->derece == 3)) {
        long nsv = m->bas[10];
        printf("#define MODEL_K %d\n#define MODEL_NSV %ld\n", k, nsv);
        DIZI("uint16_t", "model_sv_bas", m->bas, 11, "%u");
        DIZI("int8_t", "model_pca", m->pca, k * 784, "%d"); DIZI("float", "model_pca_carpan", m->carpan, k, "%.9ef");
        DIZI("float", "model_pca_kayma", m->kayma, k, "%.9ef"); DIZI("int8_t", "model_sv", m->sv, nsv * k, "%d");
        DIZI("int16_t", "model_coef", m->coef, nsv * 9, "%d"); DIZI("float", "model_rho", m->rho, 45, "%.9ef");
        if (m->tur == RBF) {
            printf("#define MODEL_KAYDIR %d\n#define MODEL_NKABA %d\n", m->kay, m->nkaba);
            DIZI("uint8_t", "model_ort", m->ort, 784, "%u");
            DIZI("float", "model_ustel_ince", m->ince, 1L << m->kay, "%.9ef");
            DIZI("float", "model_ustel_kaba", m->kaba, m->nkaba, "%.9ef");
        } else printf("#define MODEL_SIGMOID 0\n#define MODEL_CARPAN %.9e\n#define MODEL_SABIT %.9e\n", m->g, m->r);
    } else if (m->tur == SIGMOID) {
        long nsv = m->bas[10];
        bas(1, k, nsv, 0, m->g, m->r);
        ikili(m->bas, 22); ikili(m->pca, k * 784); ikili(m->carpan, 4 * k); ikili(m->kayma, 4 * k);
        ikili(m->sv, nsv * k); ikili(m->coef, nsv * 18); ikili(m->rho, 180);
    } else if (m->tur == ACIK) {
        bas(2, k, m->nkaba, m->derece, 0, 0);
        ikili(m->pca, k * 784); ikili(m->carpan, 4 * k); ikili(m->kayma, 4 * k); ikili(m->sv, 45L * m->nkaba);
        ikili(m->ince, 4L * m->nkaba); ikili(m->kaba, 180); ikili(m->rho, 180);
    } else return 1;
'''

ORMAN = r'''
    const Orman *m = &model; long n = 0;
    for (int t = 0; t < m->agac; t++) { /* düğüm sayısı: en sağdaki yaprak */
        long d = m->kok[t]; while (m->sag[d] >= 0) d = m->sag[d]; if (d + 1 > n) n = d + 1; }
    bas(3, m->agac, n, 0, 0, 0);
    ikili(m->kok, 4L * m->agac); ikili(m->piksel, 2 * n); ikili(m->esik, n); ikili(m->sag, 4 * n);
'''

SOFTMAX = r'''
    bas(4, 0, 0, 0, 0, 0); ikili(W, 4 * 7840); ikili(b, 40);
'''


def donustur(ckok, yol, cikti, gecici):
    ad, s = yol.stem, yol.read_text(encoding="utf-8")
    baslik = re.match(r"/\* \w+: (.*?)\n", s)[1].translate(str.maketrans("çğıöşüÇĞİÖŞÜ", "cgiosuCGIOSU"))
    baslik = re.sub(r'[^ -~]|["\\]', "_", baslik)
    dokum = (AG if re.search(r"const Ag \w+_modeli", s) else SVM if "const Svm " in s
             else ORMAN if "static const Orman model" in s else SOFTMAX)
    assert re.findall(r"^#include .*", s, re.M) == ['#include "../rakam.h"'], yol
    (gecici / "modeller").mkdir(exist_ok=True)
    (gecici / "rakam.h").write_bytes((ckok / "rakam.h").read_bytes())
    (gecici / "modeller" / yol.name).write_text(s, encoding="utf-8")
    d = DOKUCU.replace("DOKUM", dokum.replace("AD", ad).replace("BASLIK", baslik[:50])).replace("MODEL_DOSYASI", "modeller/" + yol.name)
    (gecici / "d.c").write_text(d, encoding="utf-8")
    # model dosyasının kendi sınıflandırma işlevi bağlanmasın diye kullanılmayan bölümler atılır
    subprocess.run(["gcc", "-O1", "-w", "-ffunction-sections", "-Wl,--gc-sections", "d.c", "-o", "d"], cwd=gecici, check=True)
    ham = subprocess.run([str(gecici / "d")], capture_output=True, check=True).stdout
    hedef = cikti / ad
    if ham[:4] == b"RKM2":
        hedef.write_bytes(ham)
    else:
        (gecici / ad).write_bytes(ham)
        hedef.write_bytes(paketle(gecici / ad))


if __name__ == "__main__":
    ckok, md, cikti = (Path(x).resolve() for x in sys.argv[1:4])
    cikti.mkdir(parents=True, exist_ok=True)
    for y in sorted(md.glob("*.c")):
        with tempfile.TemporaryDirectory() as t:
            donustur(ckok, y, cikti, Path(t))
        print(y.stem, (cikti / y.stem).read_bytes()[:4].decode(), (cikti / y.stem).stat().st_size)
