package com.nexion.launcher.activity;

import android.content.Context;
import android.graphics.Matrix;
import android.graphics.drawable.Drawable;
import android.util.AttributeSet;
import androidx.appcompat.widget.AppCompatImageView;

/** Same top-aligned, aspect-preserving crop as the login video. */
public final class CariocaCoverImage extends AppCompatImageView {
    public CariocaCoverImage(Context c, AttributeSet a) { super(c, a); setScaleType(ScaleType.MATRIX); }
    @Override protected void onSizeChanged(int w, int h, int oldw, int oldh) {
        super.onSizeChanged(w,h,oldw,oldh);
        Drawable d = getDrawable();
        if (d == null || d.getIntrinsicWidth() <= 0 || d.getIntrinsicHeight() <= 0) return;
        float scale = Math.max(w / (float)d.getIntrinsicWidth(), h / (float)d.getIntrinsicHeight());
        Matrix m = new Matrix();
        m.setScale(scale, scale);
        m.postTranslate((w - d.getIntrinsicWidth()*scale)/2f, (h - d.getIntrinsicHeight()*scale)*0.15f);
        setImageMatrix(m);
    }
}
