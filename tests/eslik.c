/* SPDX-License-Identifier: MIT. Copyright (c) 2026 A. Akif T. */
/* eslik model.h girdiler(n*784 bayt) [vk]  -> her görüntü: rakam pay skor[10] */
#include <stdio.h>
#include <string.h>
#include "core.h"
int main(int argc, char **argv) {
    char e[200];
    Model *m = model_yukle(argv[1], "m", e, sizeof e);
    if (!m) { printf("RED %s\n", e); return 1; }
    FILE *f = fopen(argv[2], "rb");
    uint8_t g[784];
    Sonuc s;
    while (fread(g, 1, 784, f) == 784) {
        if (argc > 3 ? vk_calistir(m, g, &s) : motor_cpu(m, g, &s)) { puts("HATA"); return 1; }
        printf("%d", s.rakam);
        if (m->tur == T_AG) { printf(" %d", s.pay); for (int c = 0; c < 10; c++) printf(" %d", s.skor[c]); }
        putchar('\n');
    }
    model_sil(m);
    return 0;
}
