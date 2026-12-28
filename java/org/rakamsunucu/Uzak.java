// SPDX-License-Identifier: MIT
// Copyright (c) 2026 A. Akif T.
package org.rakamsunucu;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.ConnectException;
import java.net.HttpURLConnection;
import java.net.SocketTimeoutException;
import java.net.URL;
import java.net.UnknownHostException;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

/** Yük devretme istemcisi: başka bir aygıttaki sunucunun HTTP API'si. Arka plan iş parçacığından çağrılır. */
final class Uzak {
    /** İletisi kullanıcıya doğrudan gösterilir. */
    static final class Hata extends Exception {
        Hata(String s) { super(s); }
    }

    /** Boşsa uygundur; değilse alanın altında gösterilecek ileti. */
    static String adresHatasi(String a) {
        if (a.length() == 0) return "Sunucu adresini girin (örnek: 192.168.1.20).";
        if (a.startsWith("http")) return "Yalnız adresi yazın; \"http://\" gerekmez.";
        if (!a.matches("[A-Za-z0-9.\\-]{1,253}")) return "Adreste boşluk, port ya da \"/\" olmamalı.";
        if (a.matches("[0-9.]+")) {
            String[] p = a.split("\\.", -1);
            if (p.length != 4) return "IPv4 adresi dört sayıdan oluşur.";
            for (String x : p)
                if (x.length() == 0 || x.length() > 3 || Integer.parseInt(x) > 255) return "Her sayı 0–255 arasında olmalı.";
        }
        return "";
    }

    static int port(String s) {
        try {
            int p = Integer.parseInt(s.trim());
            return p >= 1 && p <= 65535 ? p : -1;
        } catch (NumberFormatException e) {
            return -1;
        }
    }

    private final String kok, anahtar;

    Uzak(String adres, int port, String anahtar) {
        this.kok = "http://" + adres + ":" + port;
        this.anahtar = anahtar;
    }

    private String iste(String yol, byte[] govde) throws Hata {
        HttpURLConnection b = null;
        try {
            b = (HttpURLConnection) new URL(kok + yol).openConnection();
            b.setConnectTimeout(1500);
            b.setReadTimeout(5000);
            b.setUseCaches(false);
            b.setRequestProperty("Connection", "close");
            if (anahtar.length() > 0) b.setRequestProperty("X-API-Key", anahtar);
            if (govde != null) {
                b.setDoOutput(true);
                b.setRequestProperty("Content-Type", "application/octet-stream");
                b.setFixedLengthStreamingMode(govde.length);
                OutputStream o = b.getOutputStream();
                try { o.write(govde); } finally { o.close(); }
            }
            int kod = b.getResponseCode();
            if (kod != 200) throw new Hata(kodIletisi(kod));
            InputStream g = b.getInputStream();
            try {
                ByteArrayOutputStream c = new ByteArrayOutputStream();
                byte[] t = new byte[4096];
                for (int n; (n = g.read(t)) > 0; ) {
                    c.write(t, 0, n);
                    if (c.size() > 100000) throw new Hata("Sunucunun yanıtı beklenenden büyük.");
                }
                return c.toString("UTF-8");
            } finally {
                g.close();
            }
        } catch (UnknownHostException e) {
            throw new Hata("Sunucu adı bulunamadı. Adresi denetleyin.");
        } catch (ConnectException e) {
            throw new Hata("Sunucuya bağlanılamadı. Sunucu açık mı, port doğru mu, aynı ağda mısınız?");
        } catch (SocketTimeoutException e) {
            throw new Hata("Sunucu zamanında yanıt vermedi (zaman aşımı).");
        } catch (IOException e) {
            throw new Hata("Ağ hatası: " + e.getMessage());
        } finally {
            if (b != null) b.disconnect();
        }
    }

    static String kodIletisi(int k) {
        switch (k) {
            case 401: return "API anahtarı eksik ya da yanlış.";
            case 403: return "Bu model ya da Vulkan sunucuda kapalı.";
            case 404: return "Sunucuda bu model yok. \"Bağlantıyı sına\" ile listeyi denetleyin.";
            case 503: return "Sunucu meşgul. Biraz sonra yeniden deneyin.";
            default: return "Sunucu hatası " + k + ".";
        }
    }

    /** Sunucuda açık modellerin kimlikleri. Güvenli olmayan adlar (URL'ye konacak) atlanır. */
    java.util.List<String> modeller() throws Hata {
        try {
            JSONArray l = new JSONObject(iste("/api/v1/models", null)).getJSONArray("models");
            java.util.List<String> s = new java.util.ArrayList<String>();
            for (int i = 0; i < l.length() && s.size() < 200; i++) {
                String id = l.getJSONObject(i).getString("id");
                if (id.matches("[A-Za-z0-9._-]{1,63}") && !s.contains(id)) s.add(id);
            }
            return s;
        } catch (JSONException e) {
            throw new Hata("Bu adresteki yanıt bir rakam sunucusundan gelmiyor.");
        }
    }

    /** Yerel.siniflandir ile aynı biçimde döner. */
    String siniflandir(String model, byte[] g28, boolean onIsleme) throws Hata {
        try {
            JSONObject j = new JSONObject(iste("/api/v1/classify?model=" + model + "&preprocess=" + (onIsleme ? 1 : 0), g28));
            JSONArray s = j.getJSONArray("scores");
            StringBuilder b = new StringBuilder();
            b.append(j.getInt("digit")).append('\t').append(j.getLong("inference_us")).append('\t')
                    .append(j.getString("score_type")).append('\t');
            for (int i = 0; i < s.length(); i++) b.append(i > 0 ? "," : "").append(s.getInt(i));
            return b.toString();
        } catch (JSONException e) {
            throw new Hata("Sunucunun yanıtı okunamadı.");
        }
    }
}
