// SPDX-License-Identifier: MIT
// Copyright (c) 2026 A. Akif T.
package org.rakamsunucu;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.os.Handler;
import android.os.IBinder;
import android.os.PowerManager;

public class SunucuServisi extends Service {
    static volatile boolean calisiyor;
    private final Handler h = new Handler();
    private PowerManager.WakeLock uyanik;
    private WifiManager.WifiLock wifi;

    private final Runnable agDenetimi = new Runnable() {
        public void run() {
            StringBuilder b = new StringBuilder("127.0.0.1\n");
            for (String a : Aglar.adresler(SunucuServisi.this)) b.append(a).append('\n');
            Yerel.adresler(b.toString());
            h.postDelayed(this, 3000);
        }
    };

    @Override
    public IBinder onBind(Intent i) { return null; }

    @Override
    public int onStartCommand(Intent i, int f, int id) {
        try {
            bildirim(); // Android 12+: arka planda yeniden başlatmada reddedilebilir
            if (calisiyor) return START_STICKY;
            Depo.yukleArkaPlanda(this);
            Depo.ayarlariUygula(this);
            Yerel.sayfa(Depo.varlik(this, "index.html"));
            if (Yerel.baslat(Depo.ayarlar(this).getInt("port", 8080)) != 0) throw new IllegalStateException("soket açılamadı");
        } catch (Exception e) {
            android.util.Log.e("RakamSunucu", "sunucu başlatılamadı", e);
            android.widget.Toast.makeText(getApplicationContext(), "Sunucu başlatılamadı: " + e.getMessage(),
                    android.widget.Toast.LENGTH_LONG).show();
            stopSelf();
            return START_NOT_STICKY;
        }
        calisiyor = true;
        uyanik = ((PowerManager) getSystemService(POWER_SERVICE))
                .newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "rakamsunucu:sunucu");
        uyanik.acquire();
        wifi = ((WifiManager) getApplicationContext().getSystemService(Context.WIFI_SERVICE))
                .createWifiLock(WifiManager.WIFI_MODE_FULL_HIGH_PERF, "rakamsunucu");
        wifi.acquire();
        agDenetimi.run();
        return START_STICKY;
    }

    private void bildirim() {
        Intent ac = new Intent(this, AnaEkran.class);
        PendingIntent p = PendingIntent.getActivity(this, 0, ac,
                Build.VERSION.SDK_INT >= 23 ? PendingIntent.FLAG_IMMUTABLE : 0);
        Notification.Builder b;
        if (Build.VERSION.SDK_INT >= 26) {
            ((NotificationManager) getSystemService(NOTIFICATION_SERVICE)).createNotificationChannel(
                    new NotificationChannel("sunucu", "Sunucu", NotificationManager.IMPORTANCE_LOW));
            b = new Notification.Builder(this, "sunucu");
        } else
            b = new Notification.Builder(this);
        b.setSmallIcon(R.drawable.bildirim).setContentTitle("Rakam Sunucu çalışıyor").setContentIntent(p).setOngoing(true);
        Notification n = Build.VERSION.SDK_INT >= 16 ? b.build() : eskiBildirim(b);
        if (Build.VERSION.SDK_INT >= 34) startForeground(1, n, ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE);
        else startForeground(1, n);
    }

    @SuppressWarnings("deprecation")
    private static Notification eskiBildirim(Notification.Builder b) { return b.getNotification(); } // API 15

    @Override
    public void onDestroy() {
        h.removeCallbacks(agDenetimi);
        Yerel.durdur();
        if (uyanik != null && uyanik.isHeld()) uyanik.release();
        if (wifi != null && wifi.isHeld()) wifi.release();
        calisiyor = false;
    }
}
