// SPDX-License-Identifier: MIT
// Copyright (c) 2026 A. Akif T.
package org.rakamsunucu;

import android.content.Context;
import android.net.ConnectivityManager;
import android.net.LinkProperties;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.os.Build;
import java.net.Inet4Address;
import java.net.InetAddress;
import java.net.NetworkInterface;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

/** Sunucunun bağlanacağı yerel adresler: mobil veri ve VPN dışındaki Wi-Fi, Ethernet, erişim noktası, USB/BT. */
final class Aglar {
    private static final String IZINLI =
            "(wlan|swlan|softap|eth|rndis|usb|ncm|p2p)[-_0-9a-z]*|ap[0-9]+|ap_br[-_0-9a-z]*|br[0-9]+|bt-pan";

    static List<String> adresler(Context c) {
        Set<String> evet = new HashSet<String>(), hayir = new HashSet<String>();
        if (Build.VERSION.SDK_INT >= 21) Api21.ayir(c, evet, hayir);
        List<String> cik = new ArrayList<String>();
        List<NetworkInterface> hepsi;
        try {
            hepsi = Collections.list(NetworkInterface.getNetworkInterfaces());
        } catch (Exception e) {
            android.util.Log.w("RakamSunucu", "ağ listesi okunamadı", e);
            return cik;
        }
        for (NetworkInterface a : hepsi) {
            String ad = a.getName();
            try {
                if (!a.isUp() || a.isLoopback()) continue;
            } catch (java.net.SocketException e) {
                continue; // arayüz bu sırada kayboldu; ötekileri etkilemesin
            }
            if (hayir.contains(ad) || !(evet.contains(ad) || ad.matches(IZINLI))) continue;
            for (InetAddress i : Collections.list(a.getInetAddresses())) {
                if (i.isLinkLocalAddress() || i.isAnyLocalAddress() || i.isMulticastAddress()) continue;
                String s = i.getHostAddress();
                if (!(i instanceof Inet4Address) && s.indexOf('%') >= 0) s = s.substring(0, s.indexOf('%'));
                cik.add(s);
            }
        }
        Collections.sort(cik);
        return cik;
    }

    /** Ayrı sınıf: eski sürümlerde bu türler yoktur, sınıf orada hiç yüklenmez. */
    private static final class Api21 {
        static void ayir(Context c, Set<String> evet, Set<String> hayir) {
            ConnectivityManager cm = (ConnectivityManager) c.getSystemService(Context.CONNECTIVITY_SERVICE);
            for (Network n : cm.getAllNetworks()) {
                NetworkCapabilities y = cm.getNetworkCapabilities(n);
                LinkProperties l = cm.getLinkProperties(n);
                if (y == null || l == null || l.getInterfaceName() == null) continue;
                if (y.hasTransport(NetworkCapabilities.TRANSPORT_CELLULAR)
                        || y.hasTransport(NetworkCapabilities.TRANSPORT_VPN))
                    hayir.add(l.getInterfaceName());
                else if (y.hasTransport(NetworkCapabilities.TRANSPORT_WIFI)
                        || y.hasTransport(NetworkCapabilities.TRANSPORT_ETHERNET))
                    evet.add(l.getInterfaceName());
            }
        }
    }
}
