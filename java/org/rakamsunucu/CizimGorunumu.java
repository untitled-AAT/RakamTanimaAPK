// SPDX-License-Identifier: MIT
// Copyright (c) 2026 A. Akif T.
package org.rakamsunucu;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.view.MotionEvent;
import android.view.View;

/** 28x28 çizim alanı; web arayüzüyle aynı fırça (0 zemin, 255 mürekkep). */
final class CizimGorunumu extends View {
    final byte[] piksel = new byte[784];
    private final Paint boya = new Paint();
    private float sx, sy;

    CizimGorunumu(Context c) {
        super(c);
        setContentDescription("Rakam çizim alanı");
    }

    boolean bos() {
        for (byte b : piksel) if (b != 0) return false;
        return true;
    }

    void temizle() {
        java.util.Arrays.fill(piksel, (byte) 0);
        invalidate();
    }

    @Override
    protected void onMeasure(int w, int h) {
        int n = MeasureSpec.getSize(w);
        int en = (int) (360 * getResources().getDisplayMetrics().density);
        n = Math.min(n, en);
        setMeasuredDimension(n, n);
    }

    @Override
    protected void onDraw(Canvas c) {
        float k = getWidth() / 28f;
        boya.setColor(0xFF000000);
        c.drawRect(0, 0, getWidth(), getHeight(), boya);
        for (int i = 0; i < 784; i++) {
            int v = piksel[i] & 255;
            if (v == 0) continue;
            boya.setColor(0xFF000000 | v * 0x010101);
            c.drawRect((i % 28) * k, (i / 28) * k, (i % 28 + 1) * k, (i / 28 + 1) * k, boya);
        }
    }

    private void firca(float x, float y) {
        for (int j = (int) Math.floor(y) - 2; j <= y + 2; j++)
            for (int i = (int) Math.floor(x) - 2; i <= x + 2; i++) {
                if (i < 0 || j < 0 || i > 27 || j > 27) continue;
                double u = Math.hypot(i + .5 - x, j + .5 - y);
                int v = (int) Math.round(255 * Math.max(0, Math.min(1, 1.7 - u)));
                if (v > (piksel[j * 28 + i] & 255)) piksel[j * 28 + i] = (byte) v;
            }
    }

    @Override
    public boolean onTouchEvent(MotionEvent e) {
        float x = e.getX() * 28 / getWidth(), y = e.getY() * 28 / getHeight();
        if (e.getAction() == MotionEvent.ACTION_DOWN) {
            getParent().requestDisallowInterceptTouchEvent(true); // çizerken sayfa kaymasın
            firca(x, y);
        } else if (e.getAction() == MotionEvent.ACTION_MOVE) {
            int n = Math.max(1, (int) Math.ceil(Math.max(Math.abs(x - sx), Math.abs(y - sy)) * 3));
            for (int k = 1; k <= n; k++) firca(sx + (x - sx) * k / n, sy + (y - sy) * k / n);
        }
        sx = x;
        sy = y;
        invalidate();
        return true;
    }
}
