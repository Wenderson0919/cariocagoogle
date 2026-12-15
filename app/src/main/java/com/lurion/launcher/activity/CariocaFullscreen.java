package com.nexion.launcher.activity;

import android.app.Dialog;
import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.ColorFilter;
import android.graphics.Matrix;
import android.graphics.PixelFormat;
import android.graphics.Rect;
import android.graphics.drawable.BitmapDrawable;
import android.graphics.drawable.Drawable;
import android.os.Build;
import android.view.View;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;

public final class CariocaFullscreen {
    private CariocaFullscreen() {}
    public static void apply(Window w) {
        if (w == null) return;
        w.addFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN);
        w.clearFlags(WindowManager.LayoutParams.FLAG_FORCE_NOT_FULLSCREEN);
        if (Build.VERSION.SDK_INT >= 28) {
            WindowManager.LayoutParams a = w.getAttributes();
            int mode = Build.VERSION.SDK_INT >= 30
                    ? WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS
                    : WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            if (a.layoutInDisplayCutoutMode != mode) {
                a.layoutInDisplayCutoutMode = mode;
                w.setAttributes(a);
            }
        }
        w.setStatusBarColor(Color.TRANSPARENT);
        w.setNavigationBarColor(Color.TRANSPARENT);
        if (Build.VERSION.SDK_INT >= 29) {
            w.setStatusBarContrastEnforced(false);
            w.setNavigationBarContrastEnforced(false);
        }
        w.getDecorView().setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_FULLSCREEN
                | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);
        if (Build.VERSION.SDK_INT >= 30) {
            w.setDecorFitsSystemWindows(false);
            WindowInsetsController c = w.getInsetsController();
            if (c != null) {
                c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                c.hide(WindowInsets.Type.systemBars());
            }
        }
    }
    public static Dialog dialog(Context c, int theme) {
        return new Dialog(c, theme) {
            @Override protected void onStart() {
                super.onStart();
                apply(getWindow());
                if (getWindow() != null) getWindow().setLayout(-1, -1);
            }
            @Override public void onWindowFocusChanged(boolean focus) {
                super.onWindowFocusChanged(focus);
                if (focus) apply(getWindow());
            }
        };
    }
    // Scale uniformly. Slightly top-aligned crop preserves the title on wide displays.
    public static Matrix videoCover(int w, int h, int sourceW, int sourceH) {
        Matrix m = new Matrix();
        if (w <= 0 || h <= 0 || sourceW <= 0 || sourceH <= 0) return m;
        float scale = Math.max(w / (float)sourceW, h / (float)sourceH);
        float dw = sourceW * scale, dh = sourceH * scale;
        m.setScale(dw / w, dh / h);
        m.postTranslate((w - dw) / 2f, (h - dh) * 0.15f);
        return m;
    }
    public static void coverBackground(View v) {
        if (v == null || !(v.getBackground() instanceof BitmapDrawable)) return;
        BitmapDrawable d = (BitmapDrawable) v.getBackground();
        // Keep the existing bitmap in memory; no new full-resolution allocation.
        v.setBackground(new CoverDrawable(d));
    }
    private static final class CoverDrawable extends Drawable {
        private final BitmapDrawable source;
        CoverDrawable(BitmapDrawable d) { source = d; }
        @Override public void draw(Canvas canvas) {
            Rect b = getBounds();
            int sw = source.getIntrinsicWidth(), sh = source.getIntrinsicHeight();
            if (sw <= 0 || sh <= 0 || b.isEmpty()) return;
            float scale = Math.max(b.width() / (float)sw, b.height() / (float)sh);
            int dw = (int)Math.ceil(sw * scale), dh = (int)Math.ceil(sh * scale);
            int x = b.left + (b.width() - dw) / 2;
            int save = canvas.save();
            canvas.clipRect(b);
            int y = b.top + Math.round((b.height() - dh) * 0.15f);
            source.setBounds(x, y, x + dw, y + dh);
            source.draw(canvas);
            canvas.restoreToCount(save);
        }
        @Override public void setAlpha(int a) { source.setAlpha(a); invalidateSelf(); }
        @Override public void setColorFilter(ColorFilter f) { source.setColorFilter(f); invalidateSelf(); }
        @Override public int getOpacity() { return PixelFormat.TRANSLUCENT; }
    }
}
