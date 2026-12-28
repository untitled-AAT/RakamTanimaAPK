// SPDX-License-Identifier: MIT
package org.rakamsunucu;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.ClipData;
import android.content.DialogInterface;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.database.Cursor;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.provider.OpenableColumns;
import android.provider.Settings;
import android.text.InputType;
import android.view.View;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.CompoundButton;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;
import java.util.ArrayList;
import java.util.List;

public class AnaEkran extends Activity {
    private static final String[] SEKME = {"Çiz", "Sunucu", "Modeller", "Hakkında"};
    private final View[] sayfalar = new View[4];
    private final TextView[] sekmeler = new TextView[4];
    private int sekme;
    private CizEkrani ciz;
    private final Handler h = new Handler();
    private Button dugme;
    private EditText port, anahtar;
    private CheckBox vulkan;
    private TextView durum, gunluk;
    private LinearLayout liste, kok;
    private String sonListe;

    private final Runnable tazele = new Runnable() {
        public void run() {
            boolean acik = SunucuServisi.calisiyor;
            dugme.setText(acik ? "Sunucuyu durdur" : "Sunucuyu başlat");
            port.setEnabled(!acik);
            StringBuilder b = new StringBuilder(acik ? "Adresler:\n" : "Sunucu kapalı.");
            if (acik) {
                int p = Depo.ayarlar(AnaEkran.this).getInt("port", 8080);
                String bagli = Yerel.durum();
                for (String a : bagli.split("\n"))
                    if (!a.isEmpty())
                        b.append("http://").append(a.indexOf(':') >= 0 ? "[" + a + "]" : a).append(':').append(p).append('\n');
                if (bagli.trim().equals("127.0.0.1")) b.append("(Wi-Fi ya da Ethernet bağlantısı yok)");
                if (bagli.isEmpty()) b.append("(bağlanılamadı; port başka bir uygulamada olabilir)");
            }
            if (Depo.yukleniyor) b.append("\nModeller yükleniyor…");
            if (!Depo.sorun.isEmpty()) b.append("\nSorun: ").append(Depo.sorun);
            degistir(durum, b.toString()); // değişmediyse dokunma: metin seçimi bozulmasın
            degistir(gunluk, Yerel.gunluk());
            modelleriGoster();
            if (sekme == 0) ciz.tazele();
            h.postDelayed(this, 1000);
        }
    };

    private static void degistir(TextView t, String s) {
        if (!s.equals(t.getText().toString())) t.setText(s);
    }

    private LinearLayout sayfa(LinearLayout govde, int i) {
        ScrollView k = new ScrollView(this);
        LinearLayout l = new LinearLayout(this);
        l.setOrientation(LinearLayout.VERTICAL);
        int p = Gorunum.dp(this, 12);
        l.setPadding(p, 0, p, p);
        k.addView(l);
        k.setVisibility(View.GONE);
        sayfalar[i] = k;
        govde.addView(k, new LinearLayout.LayoutParams(-1, -1));
        return l;
    }

    private EditText alan(LinearLayout k, String etiket, String deger, int tur) {
        k.addView(Gorunum.metin(this, etiket, 13, Gorunum.SOLUK), Gorunum.aralik(this, -1, 8));
        EditText e = new EditText(this);
        e.setSingleLine(true);
        e.setInputType(tur);
        e.setText(deger);
        e.setTextColor(Gorunum.METIN);
        k.addView(e);
        return e;
    }

    private void sec(int i) {
        sekme = i;
        for (int j = 0; j < 4; j++) {
            sayfalar[j].setVisibility(i == j ? View.VISIBLE : View.GONE);
            sekmeler[j].setTextColor(i == j ? Gorunum.BEYAZ : 0xFFB9D7DF);
            sekmeler[j].setBackgroundColor(i == j ? Gorunum.ANA : Gorunum.KOYU);
        }
        if (i == 0) ciz.tazele();
        View o = getCurrentFocus();
        if (o != null)
            ((android.view.inputmethod.InputMethodManager) getSystemService(INPUT_METHOD_SERVICE))
                    .hideSoftInputFromWindow(o.getWindowToken(), 0);
    }

    @Override
    public void onBackPressed() {
        if (sekme != 0) sec(0);
        else super.onBackPressed();
    }

    @Override
    protected void onSaveInstanceState(Bundle b) {
        super.onSaveInstanceState(b);
        b.putInt("sekme", sekme);
    }

    @Override
    protected void onCreate(Bundle durumu) {
        super.onCreate(durumu);
        LinearLayout ana = new LinearLayout(this);
        ana.setOrientation(LinearLayout.VERTICAL);
        ana.setBackgroundColor(Gorunum.ZEMIN);
        ana.setFitsSystemWindows(true);
        TextView ust = Gorunum.metin(this, "Rakam Sunucu", 20, Gorunum.BEYAZ);
        ust.setBackgroundColor(Gorunum.KOYU);
        int p = Gorunum.dp(this, 14);
        ust.setPadding(p, p, p, p);
        ana.addView(ust);
        LinearLayout serit = new LinearLayout(this);
        for (int i = 0; i < 4; i++) {
            final int j = i;
            TextView t = Gorunum.metin(this, SEKME[i], 14, Gorunum.BEYAZ);
            t.setGravity(android.view.Gravity.CENTER);
            t.setClickable(true);
            t.setFocusable(true);
            t.setOnClickListener(new View.OnClickListener() {
                public void onClick(View v) { sec(j); }
            });
            sekmeler[i] = t;
            serit.addView(t, new LinearLayout.LayoutParams(0, Gorunum.dp(this, 48), 1));
        }
        ana.addView(serit);
        LinearLayout govde = new LinearLayout(this);
        govde.setOrientation(LinearLayout.VERTICAL);
        ana.addView(govde, new LinearLayout.LayoutParams(-1, 0, 1));
        setContentView(ana);
        Depo.yukleArkaPlanda(this);
        Depo.ayarlariUygula(this);

        ciz = new CizEkrani(this, sayfa(govde, 0));

        LinearLayout s = sayfa(govde, 1);
        LinearLayout k = Gorunum.kart(this, s, "Bu aygıtı sunucu yap");
        dugme = Gorunum.dugme(this, k, "", true, new View.OnClickListener() {
            public void onClick(View v) { acKapa(); }
        });
        durum = Gorunum.metin(this, "", 14, Gorunum.METIN);
        durum.setTextIsSelectable(true);
        k.addView(durum, Gorunum.aralik(this, -1, 8));
        Gorunum.dugme(this, k, "API kılavuzu", false, new View.OnClickListener() {
            public void onClick(View v) { kilavuzAc(); }
        });
        k = Gorunum.kart(this, s, "Sunucu ayarları");
        port = alan(k, "Port (1024–65535)", String.valueOf(Depo.ayarlar(this).getInt("port", 8080)),
                InputType.TYPE_CLASS_NUMBER);
        anahtar = alan(k, "API anahtarı (boş: ağdaki herkes kullanabilir)", Depo.ayarlar(this).getString("anahtar", ""),
                InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD);
        Gorunum.dugme(this, k, "Anahtarı kaydet", false, new View.OnClickListener() {
            public void onClick(View v) {
                String a = anahtar.getText().toString().trim();
                if (!a.matches("[!-~]{0,100}")) { anahtar.setError("En çok 100 ASCII karakter, boşluksuz."); return; }
                anahtar.setError(null);
                Depo.ayarlar(AnaEkran.this).edit().putString("anahtar", a).commit();
                Depo.ayarlariUygula(AnaEkran.this);
                uyar("Kaydedildi.");
            }
        });
        vulkan = new CheckBox(this);
        vulkan.setTextColor(Gorunum.METIN);
        vulkan.setOnCheckedChangeListener(new CompoundButton.OnCheckedChangeListener() {
            public void onCheckedChanged(CompoundButton b, boolean v) {
                if (vulkanCoktu) { // kullanıcı yeniden denemek istedi
                    vulkanDene(true);
                    return;
                }
                Depo.ayarlar(AnaEkran.this).edit().putBoolean("vulkan", v).commit();
                Depo.ayarlariUygula(AnaEkran.this);
            }
        });
        vulkanDene(false);
        k.addView(vulkan);
        if (Build.VERSION.SDK_INT >= 23)
            Gorunum.dugme(this, k, "Pil kısıtlaması ayarları", false, new View.OnClickListener() {
                public void onClick(View v) {
                    try {
                        startActivity(new Intent(Settings.ACTION_IGNORE_BATTERY_OPTIMIZATION_SETTINGS));
                    } catch (Exception e) {
                        uyar("Bu aygıtta ayar ekranı yok.");
                    }
                }
            });
        k = Gorunum.kart(this, s, "İstek günlüğü (en yeni üstte; süre µs)");
        gunluk = Gorunum.metin(this, "", 12, Gorunum.METIN);
        gunluk.setTypeface(android.graphics.Typeface.MONOSPACE);
        k.addView(gunluk);

        s = sayfa(govde, 2);
        k = Gorunum.kart(this, s, "Modeller");
        k.addView(Gorunum.metin(this, "İşaretli olanlar kullanılabilir ve istemcilere açıktır. Silmek için basılı tutun.",
                13, Gorunum.SOLUK));
        Gorunum.dugme(this, k, "Model dosyası ekle (.h / .c / .rkm)", true, new View.OnClickListener() {
            public void onClick(View v) {
                Intent i = new Intent(Build.VERSION.SDK_INT >= 19 ? Intent.ACTION_OPEN_DOCUMENT : Intent.ACTION_GET_CONTENT);
                i.addCategory(Intent.CATEGORY_OPENABLE);
                i.setType("*/*");
                if (Build.VERSION.SDK_INT >= 18) i.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
                try {
                    startActivityForResult(i, 1);
                } catch (Exception e) {
                    uyar("Dosya seçici yok. Dosyaları Android/data/org.rakamsunucu/files/models içine kopyalayın.");
                }
            }
        });
        Gorunum.dugme(this, k, "Silinen gömülü modelleri geri yükle", false, new View.OnClickListener() {
            public void onClick(View v) { Depo.gomuluGeriYukle(AnaEkran.this); }
        });
        liste = new LinearLayout(this);
        liste.setOrientation(LinearLayout.VERTICAL);
        k.addView(liste);

        s = sayfa(govde, 3);
        k = Gorunum.kart(this, s, "Uygulama");
        k.addView(Gorunum.metin(this, "Uç aygıtlar için yük devretme örneği: 28×28 piksellik rakam görüntüsü bu aygıtta "
                + "ya da ağdaki bir sunucuda sınıflandırılır.\n\n© 2026 A. Akif T. · MIT lisansı. Veri kümeleri ve SVM modellerinin "
                + "tabloları MIT kapsamında değildir (CC BY-SA 3.0 ve kaynak koşulları).", 14, Gorunum.METIN), Gorunum.aralik(this, -1, 6));
        belgeDugmesi(k, "Model kartı", "MODEL_KARTI.txt");
        belgeDugmesi(k, "Lisans (MIT) ve üçüncü taraflar", "NOTICE.txt");
        k = Gorunum.kart(this, s, "Kaynak kod");
        k.addView(Gorunum.metin(this, "Bu uygulamanın kaynak kodu (MIT) ve modelleri üreten MNIST_MINI kodu uygulamanın "
                + "içindedir. MNIST_MINI arşivi veri dosyalarını da taşır; onların lisansları arşivdeki LISANSLAR.md "
                + "dosyasındadır.", 14, Gorunum.METIN), Gorunum.aralik(this, -1, 6));
        for (int i = 0; i < KAYNAK.length; i++) {
            final int no = i;
            Gorunum.dugme(this, k, KAYNAK[i][1], false, new View.OnClickListener() {
                public void onClick(View v) { kaynakKaydet(no); }
            });
        }
        k = Gorunum.kart(this, s, "MNIST");
        k.addView(Gorunum.metin(this, "Modeller ve rakam tanıma C kodu, MNIST el yazısı rakam veritabanından türetildi: "
                + "Yann LeCun, Corinna Cortes, Christopher J.C. Burges. Kaynağı NIST Special Database 1 ve 3.", 14,
                Gorunum.METIN), Gorunum.aralik(this, -1, 6));
        belgeDugmesi(k, "MNIST atfının tam metni", "MNIST.txt");
        sec(durumu == null ? 0 : durumu.getInt("sekme"));
    }

    private void belgeDugmesi(LinearLayout k, String baslik, final String dosya) {
        Gorunum.dugme(this, k, baslik, false, new View.OnClickListener() {
            public void onClick(View v) {
                try {
                    new AlertDialog.Builder(AnaEkran.this)
                            .setMessage(new String(Depo.varlik(AnaEkran.this, dosya), "UTF-8"))
                            .setPositiveButton("Tamam", null).show();
                } catch (java.io.IOException e) {
                    uyar(e.getMessage());
                }
            }
        });
    }

    private static final String[][] KAYNAK = {
            {"uygulama_kaynak.zip", "Uygulama kaynağını kaydet (.zip)", "application/zip"},
            {"MNIST_MINI_MIT.tar.gz", "MNIST_MINI kodunu kaydet (.tar.gz, 39 MB)", "application/gzip"}};
    private static final int KAYNAK_ISTEGI = 10; // + KAYNAK sırası

    /** Android 4.4+: kullanıcı yeri seçer. Daha eskisinde İndirilenler klasörüne yazılır. */
    private void kaynakKaydet(int no) {
        if (Build.VERSION.SDK_INT >= 19) {
            Intent i = new Intent(Intent.ACTION_CREATE_DOCUMENT);
            i.addCategory(Intent.CATEGORY_OPENABLE);
            i.setType(KAYNAK[no][2]);
            i.putExtra(Intent.EXTRA_TITLE, KAYNAK[no][0]);
            try {
                startActivityForResult(i, KAYNAK_ISTEGI + no);
                return;
            } catch (Exception e) {
                android.util.Log.w("RakamSunucu", "belge seçici yok", e);
            }
        }
        java.io.File d = android.os.Environment.getExternalStoragePublicDirectory(
                android.os.Environment.DIRECTORY_DOWNLOADS);
        if (Build.VERSION.SDK_INT >= 19 || (!d.isDirectory() && !d.mkdirs())) d = getExternalFilesDir(null);
        if (d == null) { uyar("Yazılabilir depolama yok."); return; }
        kaynakYaz(no, Uri.fromFile(new java.io.File(d, KAYNAK[no][0])));
    }

    private void kaynakYaz(final int no, final Uri hedef) {
        uyar("Kaydediliyor…");
        new Thread() {
            public void run() {
                String h;
                try {
                    java.io.InputStream g = getAssets().open("kaynak/" + KAYNAK[no][0]);
                    try {
                        java.io.OutputStream c = getContentResolver().openOutputStream(hedef);
                        try {
                            byte[] t = new byte[65536];
                            for (int n; (n = g.read(t)) > 0; ) c.write(t, 0, n);
                        } finally {
                            c.close();
                        }
                    } finally {
                        g.close();
                    }
                    h = "Kaydedildi: " + ("file".equals(hedef.getScheme()) ? hedef.getPath() : KAYNAK[no][0]);
                } catch (Exception e) {
                    h = "Kaydedilemedi: " + e.getMessage();
                }
                final String ileti = h;
                runOnUiThread(new Runnable() {
                    public void run() { uyar(ileti); }
                });
            }
        }.start();
    }

    private boolean vulkanCoktu;

    private void vulkanDene(boolean zorla) {
        vulkanCoktu = false;
        vulkan.setEnabled(false);
        vulkan.setText("Vulkan denetleniyor…");
        Depo.vulkanDene(this, zorla, new Depo.Sonuc() {
            public void bitti(String a) {
                boolean var = a != null && !a.isEmpty();
                vulkan.setText(a == null ? "Vulkan önceki denemede çöktü (yeniden denemek için dokunun)"
                        : var ? "Vulkan hızlandırmayı sun (" + a + ")" : "Vulkan bu aygıtta yok");
                vulkan.setEnabled(a == null || var);
                if (a == null) vulkan.setChecked(false);
                else if (var) vulkan.setChecked(Depo.ayarlar(AnaEkran.this).getBoolean("vulkan", false));
                vulkanCoktu = a == null;
                Depo.ayarlariUygula(AnaEkran.this);
            }
        });
    }

    /** Kılavuz sunucunun kendi sayfasındadır; bilgisayardan aynı adres açılarak da okunur. */
    private void kilavuzAc() {
        if (!SunucuServisi.calisiyor) { uyar("Kılavuz sunucunun sayfasındadır. Önce sunucuyu başlatın."); return; }
        String u = "http://127.0.0.1:" + Depo.ayarlar(this).getInt("port", 8080) + "/#api";
        try {
            startActivity(new Intent(Intent.ACTION_VIEW, android.net.Uri.parse(u)));
        } catch (Exception e) {
            uyar("Tarayıcı bulunamadı. Başka aygıttan yukarıdaki adresi açın.");
        }
    }

    private void acKapa() {
        Intent s = new Intent(this, SunucuServisi.class);
        if (SunucuServisi.calisiyor) {
            stopService(s);
            return;
        }
        int p;
        try { p = Integer.parseInt(port.getText().toString()); } catch (NumberFormatException e) { p = 0; }
        if (p < 1024 || p > 65535) { port.setError("Port 1024 ile 65535 arasında olmalı."); return; }
        port.setError(null);
        Depo.ayarlar(this).edit().putInt("port", p).commit();
        List<String> izin = new ArrayList<String>();
        if (Build.VERSION.SDK_INT >= 33) ekle(izin, "android.permission.POST_NOTIFICATIONS");
        if (Build.VERSION.SDK_INT >= 37) ekle(izin, "android.permission.ACCESS_LOCAL_NETWORK");
        if (!izin.isEmpty()) requestPermissions(izin.toArray(new String[0]), 2);
        else servisiBaslat();
    }

    private void ekle(List<String> l, String izin) {
        if (checkSelfPermission(izin) != PackageManager.PERMISSION_GRANTED) l.add(izin);
    }

    @Override
    public void onRequestPermissionsResult(int kod, String[] izin, int[] sonuc) {
        if (kod != 2) { uyar("İzin yanıtı alındı; işlemi yeniden deneyin."); return; }
        if (Build.VERSION.SDK_INT >= 37
                && checkSelfPermission("android.permission.ACCESS_LOCAL_NETWORK") != PackageManager.PERMISSION_GRANTED) {
            uyar("Yerel ağ izni verilmeden başka aygıtlar bağlanamaz. Uygulama ayarlarından izin verin.");
            return;
        }
        servisiBaslat();
    }

    private void servisiBaslat() {
        Intent s = new Intent(this, SunucuServisi.class);
        if (Build.VERSION.SDK_INT >= 26) startForegroundService(s);
        else startService(s);
    }

    private void modelleriGoster() {
        String m = Yerel.modeller();
        if (m.equals(sonListe)) return;
        sonListe = m;
        liste.removeAllViews();
        if (m.isEmpty()) {
            liste.addView(Gorunum.metin(this, Depo.yukleniyor ? "Modeller yükleniyor…" : "Henüz model yok.", 14,
                    Gorunum.SOLUK));
            return;
        }
        for (String satir : m.split("\n")) {
            final String[] a = satir.split("\t");
            CheckBox k = new CheckBox(this);
            k.setTextColor(Gorunum.METIN);
            k.setText(a[2] + "\n" + a[0] + "  (" + (Long.parseLong(a[3]) + 512) / 1024 + " KB)");
            k.setChecked(a[1].equals("1"));
            k.setOnCheckedChangeListener(new CompoundButton.OnCheckedChangeListener() {
                public void onCheckedChanged(CompoundButton b, boolean v) {
                    Depo.ayarlar(AnaEkran.this).edit().putBoolean("etkin:" + a[0], v).commit();
                    Yerel.modelEtkin(a[0], v);
                }
            });
            k.setOnLongClickListener(new View.OnLongClickListener() {
                public boolean onLongClick(View v) {
                    new AlertDialog.Builder(AnaEkran.this).setMessage(a[0] + " silinsin mi?")
                            .setNegativeButton("Vazgeç", null)
                            .setPositiveButton("Sil", new DialogInterface.OnClickListener() {
                                public void onClick(DialogInterface d, int w) { Depo.sil(AnaEkran.this, a[0]); }
                            }).show();
                    return true;
                }
            });
            liste.addView(k);
        }
    }

    @Override
    protected void onActivityResult(int istek, int sonuc, Intent veri) {
        if (sonuc != RESULT_OK || veri == null) return;
        int no = istek - KAYNAK_ISTEGI;
        if (no >= 0 && no < KAYNAK.length && veri.getData() != null) {
            kaynakYaz(no, veri.getData());
            return;
        }
        if (istek != 1) return;
        List<Uri> u = new ArrayList<Uri>();
        ClipData c = Build.VERSION.SDK_INT >= 16 ? veri.getClipData() : null;
        if (c != null)
            for (int i = 0; i < c.getItemCount(); i++) u.add(c.getItemAt(i).getUri());
        else if (veri.getData() != null)
            u.add(veri.getData());
        for (Uri x : u) {
            String bulunan = "model.h";
            try {
                Cursor k = getContentResolver().query(x, new String[] {OpenableColumns.DISPLAY_NAME}, null, null, null);
                if (k != null) {
                    if (k.moveToFirst() && k.getString(0) != null) bulunan = k.getString(0);
                    k.close();
                } else if (x.getLastPathSegment() != null) // eski dosya yöneticileri: file://
                    bulunan = x.getLastPathSegment();
            } catch (Exception e) {
                android.util.Log.w("RakamSunucu", "dosya adı okunamadı", e);
            }
            final String ad = bulunan;
            Depo.ekle(this, x, ad, new Depo.Sonuc() {
                public void bitti(String hata) { uyar(ad + ": " + (hata.isEmpty() ? "eklendi" : hata)); }
            });
        }
    }

    private void uyar(String s) { Toast.makeText(getApplicationContext(), s, Toast.LENGTH_LONG).show(); }

    @Override
    protected void onResume() { super.onResume(); sonListe = null; tazele.run(); }

    @Override
    protected void onPause() { h.removeCallbacks(tazele); super.onPause(); }
}
