// SPDX-License-Identifier: MIT
// Copyright (c) 2026 A. Akif T.
package org.rakamsunucu;

import android.content.Context;
import android.content.SharedPreferences;
import android.net.Uri;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.Arrays;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/** Model dosyaları ve ayarlar. Dosya işleri tek bir arka plan iş parçacığında sırayla yapılır. */
final class Depo {
    interface Sonuc { void bitti(String hata); }

    private static final long EN_BUYUK = 32L << 20;
    private static final ExecutorService IS = Executors.newSingleThreadExecutor();
    private static boolean yuklendi; // yalnız IS içinde
    static volatile boolean yukleniyor;
    /** Son yükleme sorunu (ör. yer yok); arayüzde gösterilir. */
    static volatile String sorun = "";

    static SharedPreferences ayarlar(Context c) { return c.getSharedPreferences("ayar", Context.MODE_PRIVATE); }

    private static File klasor(Context c) {
        File k = new File(c.getFilesDir(), "models");
        k.mkdirs();
        return k;
    }

    static void ayarlariUygula(Context c) {
        SharedPreferences a = ayarlar(c);
        Yerel.ayar(a.getBoolean("vulkan", false) && !a.getBoolean("vkDeneme", false), a.getString("anahtar", ""));
    }

    /**
     * Vulkan sürücüsünü arka planda dener; sonuç aygıt adıdır, yoksa boş. null: önceki deneme uygulamayı düşürmüş,
     * yeniden denenmedi. (Bozuk sürücü yüzünden uygulama her açılışta çökmesin.)
     */
    static void vulkanDene(Context c, final boolean zorla, final Sonuc s) {
        final Context u = c.getApplicationContext();
        new Thread() {
            public void run() {
                final String a = zorla || !ayarlar(u).getBoolean("vkDeneme", false) ? dene() : null;
                new Handler(Looper.getMainLooper()).post(new Runnable() {
                    public void run() { s.bitti(a); }
                });
            }

            private String dene() {
                synchronized (Depo.class) {
                    ayarlar(u).edit().putBoolean("vkDeneme", true).commit();
                    String a = Yerel.vulkanAygit();
                    ayarlar(u).edit().remove("vkDeneme").commit();
                    return a;
                }
            }
        }.start();
    }

    /** Modeller onlarca MB olabilir; arayüzü bekletmemek için arka planda yüklenir. */
    static void yukleArkaPlanda(Context c) {
        final Context u = c.getApplicationContext();
        IS.execute(new Runnable() {
            public void run() {
                if (yuklendi) return;
                yuklendi = true;
                yukle(u);
            }
        });
    }

    /** Silinen gömülü modelleri geri getirir. */
    static void gomuluGeriYukle(Context c) {
        final Context u = c.getApplicationContext();
        IS.execute(new Runnable() {
            public void run() {
                SharedPreferences.Editor e = ayarlar(u).edit().remove("gomuluZaman");
                try {
                    String[] l = u.getAssets().list("models");
                    if (l != null) for (String ad : l) e.remove("kopyalandi:" + ad);
                } catch (IOException x) {
                    sorun("gömülü modeller okunamadı: " + x.getMessage());
                }
                e.commit();
                yukle(u);
            }
        });
    }

    private static void yukle(Context c) {
        yukleniyor = true;
        sorun = "";
        try {
            gomuluKopyala(c);
            disaridanAl(c);
            File[] hepsi = klasor(c).listFiles();
            if (hepsi != null) {
                Arrays.sort(hepsi);
                for (File f : hepsi) {
                    String h = Yerel.modelEkle(f.getPath(), f.getName(), etkin(c, f.getName()));
                    if (!h.isEmpty()) sorun(f.getName() + ": " + h);
                }
            }
        } catch (IOException e) {
            sorun("modeller okunamadı: " + e.getMessage());
        } finally {
            yukleniyor = false;
        }
    }

    private static void sorun(String s) {
        Log.w("RakamSunucu", s);
        sorun = s;
    }

    /**
     * Gömülü modelleri kopyalar. İlk kurulumda hepsi; uygulama yeniden kurulunca ya da güncellenince duranlar yenilenir
     * ve yeni eklenenler gelir, kullanıcının sildikleri geri gelmez.
     */
    private static void gomuluKopyala(Context c) throws IOException {
        long zaman = kurulumZamani(c);
        if (zaman == ayarlar(c).getLong("gomuluZaman", 0)) return;
        String[] gomulu = c.getAssets().list("models");
        if (gomulu == null) return;
        eskiGomuluSil(c, gomulu);
        boolean tamam = true;
        for (String ad : gomulu) {
            File hedef = new File(klasor(c), ad);
            if (ayarlar(c).getBoolean("kopyalandi:" + ad, false) && !hedef.exists()) continue;
            try {
                InputStream g = c.getAssets().open("models/" + ad);
                try { kopyala(c, g, "gomulu_model", hedef, Long.MAX_VALUE); } finally { g.close(); }
                ayarlar(c).edit().putBoolean("kopyalandi:" + ad, true).commit();
            } catch (IOException e) {
                tamam = false; // sonraki açılışta yeniden denenir
                sorun(ad + " kopyalanamadı (boş yer yetersiz olabilir): " + e.getMessage());
            }
        }
        if (tamam) ayarlar(c).edit().putLong("gomuluZaman", zaman).commit();
    }

    /* Yeni sürümde artık bulunmayan gömülü modeller silinir; kullanıcının kendi eklediklerine dokunulmaz. */
    private static void eskiGomuluSil(Context c, String[] gomulu) {
        java.util.List<String> yeni = java.util.Arrays.asList(gomulu);
        SharedPreferences.Editor e = ayarlar(c).edit();
        for (String anahtar : ayarlar(c).getAll().keySet()) {
            if (!anahtar.startsWith("kopyalandi:")) continue;
            String ad = anahtar.substring("kopyalandi:".length());
            if (yeni.contains(ad)) continue;
            File f = new File(klasor(c), ad);
            if (f.exists() && !f.delete()) sorun(ad + " silinemedi");
            else e.remove(anahtar).remove("etkin:" + ad);
        }
        e.commit();
    }

    private static long kurulumZamani(Context c) {
        try {
            return c.getPackageManager().getPackageInfo(c.getPackageName(), 0).lastUpdateTime;
        } catch (Exception e) {
            return -1;
        }
    }

    /** adb push ile bırakılanlar: Android/data/org.rakamsunucu/files/models */
    private static void disaridanAl(Context c) {
        File dis = c.getExternalFilesDir("models");
        File[] yeni = dis == null ? null : dis.listFiles();
        if (yeni == null) return;
        for (File f : yeni) {
            if (!f.getName().matches(".*\\.(h|c|rkm)")) continue;
            String h;
            try {
                InputStream g = new FileInputStream(f);
                try { h = kaydet(c, f.getName(), g); } finally { g.close(); }
            } catch (IOException e) {
                h = String.valueOf(e.getMessage());
            }
            if (h.isEmpty()) f.delete(); // alınamayan dosya yerinde kalır
            else sorun(f.getName() + ": " + h);
        }
    }

    private static boolean etkin(Context c, String ad) {
        return ayarlar(c).getBoolean("etkin:" + ad, true);
    }

    private static void kopyala(Context c, InputStream g, String geciciAd, File hedef, long sinir) throws IOException {
        File gecici = new File(c.getCacheDir(), geciciAd);
        boolean tamam = false;
        try {
            OutputStream cik = new FileOutputStream(gecici);
            try {
                byte[] t = new byte[65536];
                long toplam = 0;
                for (int n; (n = g.read(t)) > 0; ) {
                    if ((toplam += n) > sinir) throw new IOException("dosya 32 MB'tan büyük");
                    cik.write(t, 0, n);
                }
            } finally {
                cik.close();
            }
            if (hedef != null && !gecici.renameTo(hedef)) throw new IOException("dosya kaydedilemedi");
            tamam = true;
        } finally {
            if (!tamam) gecici.delete();
        }
    }

    /** Seçilen dosyayı arka planda ekler; sonuç ana iş parçacığında bildirilir. */
    static void ekle(Context c, final Uri kaynak, final String ad, final Sonuc s) {
        final Context u = c.getApplicationContext();
        IS.execute(new Runnable() {
            public void run() {
                String h;
                try {
                    InputStream g = u.getContentResolver().openInputStream(kaynak);
                    if (g == null) throw new IOException("dosya açılamadı");
                    try { h = kaydet(u, ad, g); } finally { g.close(); }
                } catch (Exception e) {
                    h = e.getMessage() == null ? e.toString() : e.getMessage();
                }
                final String hata = h;
                new Handler(Looper.getMainLooper()).post(new Runnable() {
                    public void run() { s.bitti(hata); }
                });
            }
        });
    }

    /** Dosyayı kopyalar ve doğrular. Dönüş: boş = tamam, değilse hata. */
    private static String kaydet(Context c, String ad, InputStream girdi) throws IOException {
        ad = ad.replaceAll("[^A-Za-z0-9._-]", "_");
        if (ad.length() == 0 || ad.startsWith(".")) ad = "m" + ad;
        if (ad.length() > 63) ad = ad.substring(ad.length() - 63);
        kopyala(c, girdi, "yeni_model", null, EN_BUYUK);
        File gecici = new File(c.getCacheDir(), "yeni_model");
        String hata = Yerel.modelEkle(gecici.getPath(), ad, etkin(c, ad));
        if (hata.isEmpty() && !gecici.renameTo(new File(klasor(c), ad))) {
            Yerel.modelSil(ad);
            hata = "dosya kaydedilemedi";
        }
        gecici.delete();
        return hata;
    }

    static void sil(Context c, final String ad) {
        final Context u = c.getApplicationContext();
        IS.execute(new Runnable() {
            public void run() {
                Yerel.modelSil(ad);
                new File(klasor(u), ad).delete();
                ayarlar(u).edit().remove("etkin:" + ad).commit();
            }
        });
    }

    static byte[] varlik(Context c, String ad) throws IOException {
        InputStream g = c.getAssets().open(ad);
        try {
            ByteArrayOutputStream b = new ByteArrayOutputStream();
            byte[] t = new byte[8192];
            for (int n; (n = g.read(t)) > 0; ) b.write(t, 0, n);
            return b.toByteArray();
        } finally {
            g.close();
        }
    }
}
