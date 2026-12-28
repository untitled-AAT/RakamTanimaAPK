/* SPDX-License-Identifier: MIT. Copyright (c) 2026 A. Akif T. */
/* Sunucuyu bilgisayarda çalıştırır: host PORT sayfa.html model.h... */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "core.h"
int main(int argc, char **argv) {
    static char h[100000], e[200], l[40000];
    FILE *f = fopen(argv[2], "rb");
    size_t n = fread(h, 1, sizeof h, f);
    fclose(f);
    sunucu_sayfa(h, n);
    for (int i = 3; i < argc; i++) {
        const char *ad = strrchr(argv[i], '/');
        ad = ad ? ad + 1 : argv[i];
        if (sunucu_model_ekle(argv[i], ad, 1, e, sizeof e)) printf("RED %s: %s\n", ad, e);
    }
    sunucu_model_listesi(l, sizeof l);
    printf("%svulkan=%d %s\n", l, vk_hazir(), vk_aygit());
    sunucu_ayar(getenv("VK_KAPALI") ? 0 : 1, getenv("ANAHTAR"));
    sunucu_adresler("127.0.0.1\n");
    sunucu_baslat(atoi(argv[1]));
    fflush(stdout);
    for (;;) pause();
}
