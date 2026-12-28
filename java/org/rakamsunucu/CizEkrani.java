// SPDX-License-Identifier: MIT
// Copyright (c) 2026 A. Akif T.
package org.rakamsunucu;

import android.app.Activity;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.os.Build;
import android.os.Handler;
import android.text.InputType;
import android.view.Gravity;
import android.view.View;
import android.widget.AdapterView;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.RadioButton;
import android.widget.RadioGroup;
import android.widget.Spinner;
import android.widget.TextView;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/** Çizim, sınıflandırma ve yük devretme: cihazda, sunucuda ya da otomatik (sunucu yoksa cihazda). */
final class CizEkrani {
    private static final String VARSAYILAN = "cnn_16_32_64";
    private static final int CIHAZ = 1, SUNUCU = 2, OTO = 3;

    private final Activity a;
    private final Handler h = new Handler();
    private final CizimGorunumu cizim;
    private final Spinner model;
    private final RadioGroup kip;
    private final LinearLayout uzakKutu;
    private final EditText adres, port, anahtar;
    private final CheckBox onIsleme;
    private final TextView sonuc, ayrinti, skorlar, baglanti;
    private final Button siniflandir, olc;
    private final ArrayAdapter<String> modeller;
    private final List<String> kimlik = new ArrayList<String>();
    private boolean dokundu;
    private final List<String> yerel = new ArrayList<String>(); // bu aygıtta açık modeller
    private final List<String> etiket = new ArrayList<String>();

    CizEkrani(Activity a, LinearLayout kok) {
        this.a = a;
        SharedPreferences ay = Depo.ayarlar(a);
        LinearLayout k = Gorunum.kart(a, kok, "Bir rakam çizin (0–9)");
        cizim = new CizimGorunumu(a);
        LinearLayout.LayoutParams p = Gorunum.aralik(a, -1, 8);
        p.gravity = Gravity.CENTER_HORIZONTAL;
        k.addView(cizim, p);
        siniflandir = Gorunum.dugme(a, k, "Sınıflandır", true, new View.OnClickListener() {
            public void onClick(View v) { calistir(1); }
        });
        Gorunum.dugme(a, k, "Temizle", false, new View.OnClickListener() {
            public void onClick(View v) {
                cizim.temizle();
                goster("–", "", "");
            }
        });
        sonuc = Gorunum.metin(a, "–", 64, Gorunum.ANA);
        sonuc.setGravity(Gravity.CENTER);
        k.addView(sonuc, new LinearLayout.LayoutParams(-1, -2));
        ayrinti = Gorunum.metin(a, "", 14, Gorunum.METIN);
        ayrinti.setGravity(Gravity.CENTER);
        k.addView(ayrinti);
        skorlar = Gorunum.metin(a, "", 12, Gorunum.SOLUK);
        skorlar.setTypeface(android.graphics.Typeface.MONOSPACE);
        k.addView(skorlar, Gorunum.aralik(a, -1, 8));

        k = Gorunum.kart(a, kok, "Nerede çalışsın?");
        kip = new RadioGroup(a);
        secenek(CIHAZ, "Bu cihazda (çevrimdışı çalışır)");
        secenek(SUNUCU, "Uzak sunucuda (yük devretme)");
        secenek(OTO, "Otomatik: sunucu yoksa bu cihazda");
        k.addView(kip);
        uzakKutu = new LinearLayout(a);
        uzakKutu.setOrientation(LinearLayout.VERTICAL);
        adres = alan("Sunucu adresi (örnek: 192.168.1.20)", ay.getString("uzakAdres", ""),
                InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_URI);
        port = alan("Port", String.valueOf(ay.getInt("uzakPort", 8080)), InputType.TYPE_CLASS_NUMBER);
        anahtar = alan("API anahtarı (sunucuda ayarlıysa)", ay.getString("uzakAnahtar", ""),
                InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_PASSWORD);
        Gorunum.dugme(a, uzakKutu, "Bağlantıyı sına", false, new View.OnClickListener() {
            public void onClick(View v) { sina(); }
        });
        baglanti = Gorunum.metin(a, "", 13, Gorunum.METIN);
        uzakKutu.addView(baglanti);
        k.addView(uzakKutu);
        kip.setOnCheckedChangeListener(new RadioGroup.OnCheckedChangeListener() {
            public void onCheckedChanged(RadioGroup g, int i) {
                Depo.ayarlar(CizEkrani.this.a).edit().putInt("kip", i).commit();
                uzakKutu.setVisibility(i == CIHAZ ? View.GONE : View.VISIBLE);
                if (model != null) {
                    tazele();
                    sessizListeAl();
                }
            }
        });
        kip.check(ay.getInt("kip", CIHAZ));
        uzakKutu.setVisibility(kip.getCheckedRadioButtonId() == CIHAZ ? View.GONE : View.VISIBLE);

        k = Gorunum.kart(a, kok, "Model");
        model = new Spinner(a);
        modeller = new ArrayAdapter<String>(a, android.R.layout.simple_spinner_item);
        modeller.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        model.setAdapter(modeller);
        // Yalnız kullanıcının seçtiği kaydedilir: liste yüklenirken Spinner'ın kendi seçimi tercihi ezmesin.
        model.setOnTouchListener(new View.OnTouchListener() {
            public boolean onTouch(View v, android.view.MotionEvent e) {
                dokundu = true;
                return false;
            }
        });
        model.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            public void onItemSelected(AdapterView<?> g, View v, int i, long l) {
                if (dokundu && i < kimlik.size())
                    Depo.ayarlar(CizEkrani.this.a).edit().putString("secilenModel", kimlik.get(i)).commit();
                dokundu = false;
            }
            public void onNothingSelected(AdapterView<?> g) { }
        });
        k.addView(model);
        onIsleme = new CheckBox(a);
        onIsleme.setText("Ön işleme (ortala ve ölçekle)");
        onIsleme.setTextColor(Gorunum.METIN);
        onIsleme.setChecked(true);
        k.addView(onIsleme);
        olc = Gorunum.dugme(a, k, "Süre ölç (20 tekrar)", false, new View.OnClickListener() {
            public void onClick(View v) { calistir(20); }
        });
        tazele();
        sessizListeAl();
    }

    private void secenek(int id, String s) {
        RadioButton r = new RadioButton(a);
        r.setId(id);
        r.setText(s);
        r.setTextColor(Gorunum.METIN);
        kip.addView(r);
    }

    private EditText alan(String etiket, String deger, int tur) {
        uzakKutu.addView(Gorunum.metin(a, etiket, 13, Gorunum.SOLUK), Gorunum.aralik(a, -1, 8));
        EditText e = new EditText(a);
        e.setSingleLine(true);
        e.setInputType(tur);
        e.setText(deger);
        e.setTextColor(Gorunum.METIN);
        uzakKutu.addView(e);
        return e;
    }

    /** Adres ve port alanlarının anahtarı; sunucu listesi yalnız alındığı adres için geçerlidir. */
    private String hedef() {
        return adres.getText().toString().trim() + ":" + port.getText().toString().trim();
    }

    /** Son alınan sunucu listesi (kalıcı: sunucu kapalıyken de görünür). Başka adres için boştur. */
    private List<String> sunucuModelleri() {
        String[] x = Depo.ayarlar(a).getString("uzakListe", "").split("\n");
        if (x.length < 2 || !x[0].equals(hedef())) return new ArrayList<String>();
        return new ArrayList<String>(Arrays.asList(x).subList(1, x.length));
    }

    private void listeyiSakla(String hedef, List<String> l) {
        StringBuilder b = new StringBuilder(hedef);
        for (String s : l) b.append('\n').append(s);
        Depo.ayarlar(a).edit().putString("uzakListe", b.toString()).commit();
        tazele();
    }

    /** Uzak kip seçiliyse ve adres geçerliyse listeyi uyarı ya da izin penceresi açmadan yeniler. */
    private void sessizListeAl() {
        if (kip.getCheckedRadioButtonId() == CIHAZ) return;
        String ad = adres.getText().toString().trim();
        final int p = Uzak.port(port.getText().toString());
        String k = anahtar.getText().toString().trim();
        if (Uzak.adresHatasi(ad).length() > 0 || p < 0 || !k.matches("[!-~]{0,100}")) return;
        if (Build.VERSION.SDK_INT >= 37
                && a.checkSelfPermission("android.permission.ACCESS_LOCAL_NETWORK") != PackageManager.PERMISSION_GRANTED)
            return;
        final Uzak u = new Uzak(ad, p, k);
        final String hedef = hedef();
        new Thread() {
            public void run() {
                try {
                    final List<String> l = u.modeller();
                    h.post(new Runnable() {
                        public void run() { listeyiSakla(hedef, l); }
                    });
                } catch (Uzak.Hata e) {
                    android.util.Log.i("RakamSunucu", "sunucu listesi alınamadı: " + e.getMessage());
                }
            }
        }.start();
    }

    /** Model listesi yüklendikçe, kip değiştikçe ve sunucu listesi geldikçe güncellenir. */
    void tazele() {
        yerel.clear();
        for (String s : Yerel.modeller().split("\n")) {
            String[] x = s.split("\t");
            if (x.length > 3 && x[1].equals("1")) yerel.add(x[0]);
        }
        int k = kip.getCheckedRadioButtonId();
        List<String> uzakta = k == CIHAZ ? new ArrayList<String>() : sunucuModelleri();
        List<String> yeni = new ArrayList<String>(uzakta.isEmpty() ? yerel : uzakta);
        if (k == OTO) for (String s : yerel) if (!yeni.contains(s)) yeni.add(s);
        List<String> ad = new ArrayList<String>();
        for (String s : yeni)
            ad.add(!yerel.contains(s) ? s + " (yalnız sunucuda)"
                    : k == OTO && !uzakta.isEmpty() && !uzakta.contains(s) ? s + " (yalnız cihazda)" : s);
        if (ad.equals(etiket)) return;
        etiket.clear();
        etiket.addAll(ad);
        kimlik.clear();
        kimlik.addAll(yeni);
        modeller.clear();
        for (String s : ad) modeller.add(s);
        String eski = Depo.ayarlar(a).getString("secilenModel", VARSAYILAN);
        int i = yeni.indexOf(eski);
        if (i < 0) i = yeni.indexOf(VARSAYILAN);
        if (i >= 0) model.setSelection(i);
    }

    /** Alanları doğrular; hata varsa alanın altında gösterir ve null döner. */
    private Uzak uzak() {
        String ad = adres.getText().toString().trim();
        String hata = Uzak.adresHatasi(ad);
        int p = Uzak.port(port.getText().toString());
        String k = anahtar.getText().toString().trim();
        adres.setError(hata.length() == 0 ? null : hata);
        port.setError(p > 0 ? null : "Port 1 ile 65535 arasında olmalı.");
        boolean ascii = k.matches("[!-~]{0,100}");
        anahtar.setError(ascii ? null : "En çok 100 ASCII karakter, boşluksuz.");
        if (hata.length() > 0 || p < 0 || !ascii) return null;
        if (Build.VERSION.SDK_INT >= 37
                && a.checkSelfPermission("android.permission.ACCESS_LOCAL_NETWORK") != PackageManager.PERMISSION_GRANTED) {
            a.requestPermissions(new String[] {"android.permission.ACCESS_LOCAL_NETWORK"}, 3);
            return null;
        }
        Depo.ayarlar(a).edit().putString("uzakAdres", ad).putInt("uzakPort", p).putString("uzakAnahtar", k).commit();
        return new Uzak(ad, p, k);
    }

    private void sina() {
        final Uzak u = uzak();
        if (u == null) return;
        renkli(baglanti, "Bağlanılıyor…", Gorunum.SOLUK);
        final String hedef = hedef();
        new Thread() {
            public void run() {
                String s;
                boolean tamam = false;
                try {
                    final List<String> l = u.modeller();
                    h.post(new Runnable() {
                        public void run() { listeyiSakla(hedef, l); }
                    });
                    s = "Bağlantı tamam: sunucuda " + l.size() + " model açık.";
                    tamam = true;
                } catch (Uzak.Hata e) {
                    s = e.getMessage();
                }
                final String m = s;
                final int renk = tamam ? Gorunum.ANA : Gorunum.VURGU;
                h.post(new Runnable() {
                    public void run() { renkli(baglanti, m, renk); }
                });
            }
        }.start();
    }

    private static void renkli(TextView t, String s, int renk) {
        t.setTextColor(renk);
        t.setText(s);
    }

    private void goster(String r, String d, String s) {
        sonuc.setText(r);
        renkli(ayrinti, d, Gorunum.METIN);
        skorlar.setText(s);
    }

    /** tekrar > 1: aynı görüntüyle süre ölçümü (ortanca). */
    private void calistir(final int tekrar) {
        if (cizim.bos()) { goster("–", "Önce çizim alanına bir rakam çizin.", ""); return; }
        int i = model.getSelectedItemPosition();
        if (i < 0 || i >= kimlik.size()) {
            goster("–", Depo.yukleniyor ? "Modeller yükleniyor; birazdan yeniden deneyin." : "Açık model yok.", "");
            return;
        }
        final String id = kimlik.get(i);
        final int k = kip.getCheckedRadioButtonId();
        final Uzak u = k == CIHAZ ? null : uzak();
        if (k != CIHAZ && u == null) return;
        final byte[] g = cizim.piksel.clone();
        final boolean on = onIsleme.isChecked();
        // Sunucu yoksa kullanılacak model: seçilen cihazda yoksa varsayılan (o da yoksa ilk açık model)
        final String yedek = yerel.contains(id) ? id : yerel.contains(VARSAYILAN) ? VARSAYILAN
                : yerel.isEmpty() ? null : yerel.get(0);
        if (k == CIHAZ && !yerel.contains(id)) { goster("–", "Bu model cihazda yok.", ""); return; }
        siniflandir.setEnabled(false);
        olc.setEnabled(false);
        goster("…", "Hesaplanıyor…", "");
        new Thread() {
            public void run() {
                String r = null, yer = "Bu cihazda", not = "";
                long[] sure = new long[tekrar];
                long cikarim = 0;
                boolean uzakta = u != null;
                for (int t = 0; t < tekrar; t++) {
                    long t0 = System.nanoTime();
                    if (uzakta) {
                        try {
                            r = u.siniflandir(id, g, on);
                            yer = "Uzak sunucuda";
                        } catch (Uzak.Hata e) {
                            if (k == SUNUCU) { r = "!" + e.getMessage(); break; }
                            uzakta = false; // otomatik: cihaza dön
                            not = "Sunucu kullanılamadı: " + e.getMessage() + "\n";
                            if (yedek == null) { r = "!" + not + "Cihazda açık model yok."; break; }
                            if (!yedek.equals(id)) not += id + " cihazda yok; " + yedek + " kullanıldı.\n";
                            t0 = System.nanoTime();
                            t = -1;
                            continue;
                        }
                    } else {
                        r = Yerel.siniflandir(yedek, g, on, false);
                        if (r.startsWith("!")) break;
                    }
                    sure[t] = (System.nanoTime() - t0) / 1000;
                    cikarim = Long.parseLong(r.split("\t")[1]);
                }
                Arrays.sort(sure);
                final String s = r, y = yer, n = not;
                final long toplam = sure[tekrar / 2], c = cikarim;
                h.post(new Runnable() {
                    public void run() {
                        siniflandir.setEnabled(true);
                        olc.setEnabled(true);
                        yaz(s, y, n, toplam, c, tekrar);
                    }
                });
            }
        }.start();
    }

    private void yaz(String r, String yer, String not, long toplam, long cikarim, int tekrar) {
        if (r.startsWith("!")) {
            goster("–", r.substring(1), "");
            ayrinti.setTextColor(Gorunum.VURGU);
            return;
        }
        String[] x = r.split("\t");
        int d = Integer.parseInt(x[0]);
        String durum = d == -1 ? "Emin değil; daha belirgin çizin.\n" : d == -2 ? "Çizim boş ya da çok soluk.\n"
                : d == -3 ? "Çizim çok karmaşık; tek bir rakam çizin.\n" : "";
        String sure = tekrar > 1 ? "Ortanca toplam " + bicim(toplam) + " (" + tekrar + " tekrar)"
                : "Toplam " + bicim(toplam);
        StringBuilder b = new StringBuilder();
        if (d >= -1 && x.length > 3) {
            String[] s = x[3].split(",");
            long en = Long.MIN_VALUE, az = Long.MAX_VALUE;
            for (String v : s) {
                en = Math.max(en, Long.parseLong(v));
                az = Math.min(az, Long.parseLong(v));
            }
            b.append(x[2].equals("votes") ? "Oylar\n" : "Skorlar (göreli)\n");
            for (int i = 0; i < s.length; i++) {
                int u = en == az ? 0 : (int) ((Long.parseLong(s[i]) - az) * 20 / (en - az));
                b.append(i).append(' ');
                for (int j = 0; j < u; j++) b.append('█');
                b.append('\n');
            }
        }
        goster(d >= 0 ? String.valueOf(d) : "?",
                not + durum + yer + " · çıkarım " + bicim(cikarim) + "\n" + sure, b.toString());
    }

    private static String bicim(long us) {
        return us < 1000 ? us + " µs" : String.format(java.util.Locale.US, "%.1f ms", us / 1000.0);
    }
}
