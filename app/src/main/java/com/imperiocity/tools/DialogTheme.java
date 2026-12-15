package com.imperiocity.tools;

import android.graphics.drawable.GradientDrawable;
import android.util.Log;
import android.view.View;
import android.widget.ImageView;
import android.widget.TextView;

/* loaded from: classes27.dex */
public final class DialogTheme {
    public static void apply(View view) {
        try {
            paint(view, "dialog", -821622516, -737671160, 4.0f, 0);
            paint(view, "dialog_list", 0, 0, 1.0f, 0);
            paint(view, "dialog_input_layout", -653580488, -653778899, 3.0f, -4941003);
            paint(view, "button_positive", -2574592, -4826086, 25.0f, 0);
            paint(view, "button_negative", -1459025655, -1459025655, 25.0f, -3690713);
            View viewByName = byName(view, "dialog_list_recycler");
            if (viewByName != null) {
                viewByName.setVerticalScrollBarEnabled(false);
            }
            View viewByName2 = byName(view, "dialog");
            View viewByName3 = byName(view, "dialog_body");
            int i = view.getResources().getDisplayMetrics().widthPixels;
            if (viewByName2 != null) {
                viewByName2.setMinimumWidth((int) (i * 0.38f));
            }
            if (viewByName3 != null) {
                viewByName3.setMinimumWidth((int) (i * 0.31f));
            }
            buttonWidth(view, "button_positive_text", i);
            buttonWidth(view, "button_negative_text", i);
            label(view, "button_positive_text", -1);
            label(view, "button_negative_text", -1);
        } catch (RuntimeException e) {
            Log.w("ImperioDialog", "Tema nao aplicado", e);
        }
    }

    private static void background(View view, GradientDrawable gradientDrawable) {
        if (view == null) {
            return;
        }
        int paddingLeft = view.getPaddingLeft();
        int paddingTop = view.getPaddingTop();
        int paddingRight = view.getPaddingRight();
        int paddingBottom = view.getPaddingBottom();
        view.setBackground(gradientDrawable);
        view.setPadding(paddingLeft, paddingTop, paddingRight, paddingBottom);
    }

    private static void buttonWidth(View view, String str, int i) {
        View viewByName = byName(view, str);
        if (viewByName instanceof TextView) {
            TextView textView = (TextView) viewByName;
            textView.setMinWidth((int) (i * 0.055f));
            textView.setGravity(17);
        }
    }

    private static View byName(View view, String str) {
        int identifier = view.getResources().getIdentifier(str, "id", view.getContext().getPackageName());
        if (identifier == 0) {
            return null;
        }
        return view.findViewById(identifier);
    }

    private static int dp(View view, float f) {
        return Math.max(1, (int) ((f * view.getResources().getDisplayMetrics().density) + 0.5f));
    }

    private static void label(View view, String str, int i) {
        View viewByName = byName(view, str);
        if (viewByName instanceof TextView) {
            ((TextView) viewByName).setTextColor(i);
        }
    }

    private static void paint(View view, String str, int i, int i2, float f, int i3) {
        View viewByName = byName(view, str);
        if (viewByName != null) {
            background(viewByName, shape(viewByName, i, i2, f, i3));
        }
    }

    public static void row(View view, ImageView imageView) {
        if (view == null || imageView == null) {
            return;
        }
        try {
            background(view, shape(view, -922144440, -804768436, 3.0f, -16048859));
            view.setPadding(view.getPaddingLeft(), view.getPaddingTop(), 0, view.getPaddingBottom());
            imageView.setImageDrawable(shape(imageView, -5350889, -2639104, 3.0f, 0));
        } catch (RuntimeException e) {
            Log.w("ImperioDialog", "Tema de linha nao aplicado", e);
        }
    }

    private static GradientDrawable shape(View view, int i, int i2, float f, int i3) {
        GradientDrawable gradientDrawable = new GradientDrawable(GradientDrawable.Orientation.LEFT_RIGHT, new int[]{i, i2});
        gradientDrawable.setShape(0);
        gradientDrawable.setCornerRadius(dp(view, f));
        if (i3 != 0) {
            gradientDrawable.setStroke(dp(view, 1.0f), i3);
        }
        return gradientDrawable;
    }
}
