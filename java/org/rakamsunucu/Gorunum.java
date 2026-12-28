// SPDX-License-Identifier: MIT
// Copyright (c) 2026 A. Akif T.
package org.rakamsunucu;

import android.content.Context;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.StateListDrawable;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;

/** Renkler sunumla aynıdır; bütün ekranlar bu yardımcılarla kurulur. */
final class Gorunum {
    static final int KOYU = 0xFF0B2A33, ANA = 0xFF007A99, VURGU = 0xFFE36414, ZEMIN = 0xFFEEF4F5,
            METIN = 0xFF17252B, SOLUK = 0xFF5F7078, BEYAZ = 0xFFFFFFFF;

    static int dp(Context c, int n) { return (int) (n * c.getResources().getDisplayMetrics().density + .5f); }

    static GradientDrawable kutu(Context c, int renk, int yaricap) {
        GradientDrawable g = new GradientDrawable();
        g.setColor(renk);
        g.setCornerRadius(dp(c, yaricap));
        return g;
    }

    static LinearLayout.LayoutParams aralik(Context c, int en, int ust) {
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(en, LinearLayout.LayoutParams.WRAP_CONTENT);
        p.topMargin = dp(c, ust);
        return p;
    }

    static TextView metin(Context c, String s, int boy, int renk) {
        TextView t = new TextView(c);
        t.setText(s);
        t.setTextSize(boy);
        t.setTextColor(renk);
        return t;
    }

    static LinearLayout kart(Context c, LinearLayout ust, String baslik) {
        LinearLayout k = new LinearLayout(c);
        k.setOrientation(LinearLayout.VERTICAL);
        k.setBackgroundDrawable(kutu(c, BEYAZ, 10));
        int p = dp(c, 14);
        k.setPadding(p, p, p, p);
        ust.addView(k, aralik(c, LinearLayout.LayoutParams.MATCH_PARENT, 12));
        if (baslik != null) {
            TextView t = metin(c, baslik, 16, KOYU);
            t.setTypeface(Typeface.DEFAULT_BOLD);
            k.addView(t);
        }
        return k;
    }

    static Button dugme(Context c, LinearLayout ust, String s, boolean ana, View.OnClickListener d) {
        Button b = new Button(c);
        b.setText(s);
        b.setTextColor(ana ? BEYAZ : ANA);
        StateListDrawable z = new StateListDrawable();
        z.addState(new int[] {android.R.attr.state_pressed}, kutu(c, ana ? KOYU : 0xFFB9D7DF, 8));
        z.addState(new int[] {}, kutu(c, ana ? ANA : ZEMIN, 8));
        b.setBackgroundDrawable(z);
        b.setMinHeight(dp(c, 48));
        b.setOnClickListener(d);
        ust.addView(b, aralik(c, LinearLayout.LayoutParams.MATCH_PARENT, 8));
        return b;
    }
}
