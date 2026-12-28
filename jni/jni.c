/* SPDX-License-Identifier: MIT. Copyright (c) 2026 A. Akif T. */
#include <jni.h>
#include <stdlib.h>
#include <string.h>
#include "core.h"

#define F(tip, ad) JNIEXPORT tip JNICALL Java_org_rakamsunucu_Yerel_##ad
#define AL(s) const char *c_##s = (*e)->GetStringUTFChars(e, s, NULL)
#define BIRAK(s) (*e)->ReleaseStringUTFChars(e, s, c_##s)

/* Metinler ham UTF-8 bayt olarak döner, Java tarafında çözülür (NewStringUTF bozuk UTF-8'de uygulamayı düşürür). */
static jbyteArray baytlar(JNIEnv *e, const char *b) {
    jsize n = (jsize)strlen(b);
    jbyteArray a = (*e)->NewByteArray(e, n);
    if (a) (*e)->SetByteArrayRegion(e, a, 0, n, (const jbyte *)b);
    return a;
}
static jbyteArray metin(JNIEnv *e, void (*f)(char *, size_t)) {
    size_t n = 80000;
    char *b = malloc(n);
    if (!b) return baytlar(e, "");
    f(b, n);
    jbyteArray a = baytlar(e, b);
    free(b);
    return a;
}

F(jint, baslat)(JNIEnv *e, jclass c, jint port) { return sunucu_baslat(port); }
F(void, durdur)(JNIEnv *e, jclass c) { sunucu_durdur(); }
F(void, adresler)(JNIEnv *e, jclass c, jstring a) { AL(a); sunucu_adresler(c_a); BIRAK(a); }
F(void, ayar)(JNIEnv *e, jclass c, jboolean vk, jstring a) { AL(a); sunucu_ayar(vk, c_a); BIRAK(a); }
F(void, sayfa)(JNIEnv *e, jclass c, jbyteArray h) {
    jsize n = (*e)->GetArrayLength(e, h);
    jbyte *p = (*e)->GetByteArrayElements(e, h, NULL);
    sunucu_sayfa((const char *)p, (size_t)n);
    (*e)->ReleaseByteArrayElements(e, h, p, JNI_ABORT);
}
/* boş: başarılı; değilse hata iletisi */
F(jbyteArray, modelEkle0)(JNIEnv *e, jclass c, jstring yol, jstring id, jboolean etkin) {
    char err[200] = "";
    AL(yol);
    AL(id);
    if (sunucu_model_ekle(c_yol, c_id, etkin, err, sizeof err) && !err[0]) err[0] = '?', err[1] = 0;
    BIRAK(yol);
    BIRAK(id);
    return baytlar(e, err);
}
F(void, modelSil)(JNIEnv *e, jclass c, jstring id) { AL(id); sunucu_model_sil(c_id); BIRAK(id); }
F(void, modelEtkin)(JNIEnv *e, jclass c, jstring id, jboolean v) { AL(id); sunucu_model_etkin(c_id, v); BIRAK(id); }
F(jbyteArray, modeller0)(JNIEnv *e, jclass c) { return metin(e, sunucu_model_listesi); }
F(jbyteArray, gunluk0)(JNIEnv *e, jclass c) { return metin(e, sunucu_gunluk); }
F(jbyteArray, durum0)(JNIEnv *e, jclass c) { return metin(e, sunucu_durum); }
F(jbyteArray, vulkanAygit0)(JNIEnv *e, jclass c) { return baytlar(e, vk_aygit()); }
F(jbyteArray, yerel0)(JNIEnv *e, jclass c, jstring id, jbyteArray g, jboolean on, jboolean gpu) {
    uint8_t g28[784];
    char cik[400] = "!Görüntü 784 bayt olmalı.";
    if ((*e)->GetArrayLength(e, g) == 784) {
        (*e)->GetByteArrayRegion(e, g, 0, 784, (jbyte *)g28);
        AL(id);
        sunucu_yerel(c_id, g28, on, gpu, cik, sizeof cik);
        BIRAK(id);
    }
    return baytlar(e, cik);
}
