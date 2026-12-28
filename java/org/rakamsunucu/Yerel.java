// SPDX-License-Identifier: MIT
// Copyright (c) 2026 A. Akif T.
package org.rakamsunucu;

import java.nio.charset.Charset;

final class Yerel {
    static { System.loadLibrary("rakam"); }
    static native int baslat(int port);
    static native void durdur();
    static native void adresler(String satirlar);
    static native void ayar(boolean vulkanSun, String anahtar);
    static native void sayfa(byte[] html);
    private static native byte[] modelEkle0(String yol, String id, boolean etkin);
    static native void modelSil(String id);
    static native void modelEtkin(String id, boolean etkin);
    private static native byte[] modeller0();
    private static native byte[] gunluk0();
    private static native byte[] durum0();
    private static native byte[] vulkanAygit0();

    private static native byte[] yerel0(String id, byte[] g28, boolean onIsleme, boolean vulkan);

    private static String m(byte[] b) { return new String(b, Charset.forName("UTF-8")); }
    /** Dönüş: boş = başarılı, değilse hata iletisi. */
    static String modelEkle(String yol, String id, boolean etkin) { return m(modelEkle0(yol, id, etkin)); }
    static String modeller() { return m(modeller0()); }
    static String gunluk() { return m(gunluk0()); }
    static String durum() { return m(durum0()); }
    static String vulkanAygit() { return m(vulkanAygit0()); }
    static String siniflandir(String id, byte[] g28, boolean onIsleme, boolean vulkan) {
        return m(yerel0(id, g28, onIsleme, vulkan));
    }
}
