package com.imperiocity.dialog;

import android.app.Activity;
import android.graphics.Point;
import android.util.Log;
import android.view.View;
import android.view.ViewGroup;
import android.widget.TextView;
import androidx.constraintlayout.widget.ConstraintLayout;
import com.nexion.online.ui.dialog.DialogManager;
import com.nexion.online.ui.dialog.DialogAdapter;

/** Layout para os diálogos SA-MP existentes. Não altera conteúdo ou callbacks. */
public final class DialogLayout {
    private static View find(View root, String name) {
        int id = root.getResources().getIdentifier(name, "id", root.getContext().getPackageName());
        return id == 0 ? null : root.findViewById(id);
    }
    public static int listHeight(int rowHeight, int count, int headerHeight, int extras, int screenHeight) {
        if (rowHeight <= 0 || screenHeight <= 0) return 0;
        int rows = Math.max(1, Math.min(6, count));
        long wanted = (long) rowHeight * rows + Math.max(0, headerHeight) + Math.max(0, extras);
        int cap = (int)(screenHeight * .50f);
        return (int)Math.max(1, Math.min(wanted, cap));
    }
    public static void configure(DialogManager manager) {
        try {
            View root = manager.mMainLayout;
            Activity activity = (Activity) root.getContext();
            Point size = new Point();
            activity.getWindowManager().getDefaultDisplay().getSize(size);
            int width = root.getRootView().getWidth();
            int heightScreen = root.getRootView().getHeight();
            if (width <= 0 || heightScreen <= 0) {
                width = Math.max(size.x, size.y);
                heightScreen = Math.min(size.x, size.y);
            }
            if (width <= 0 || heightScreen <= 0) return;
            View outer = find(root, "dialog");
            int style = manager.mDialogStyle;
            boolean isList = style == 2 || style == 4 || style == 5;
            if (outer != null && manager.mDialogBody != null) {
                ViewGroup.LayoutParams op = outer.getLayoutParams();
                ViewGroup.LayoutParams bp = manager.mDialogBody.getLayoutParams();
                if (isList && op instanceof ConstraintLayout.LayoutParams && bp instanceof ConstraintLayout.LayoutParams) {
                    // O mínimo por si só não alargava a caixa no telefone do usuário.
                    op.width = (int)(width * .46f);
                    bp.width = 0; // restrições laterais preenchem o espaço, respeitando margens
                    outer.setMinimumWidth(0);
                    manager.mDialogBody.setMinimumWidth(0);
                    outer.setLayoutParams(op);
                    manager.mDialogBody.setLayoutParams(bp);
                } else if (!isList) {
                    // Caixas de texto/senha continuam se ajustando ao seu conteúdo.
                    op.width = -2;
                    bp.width = -2;
                    outer.setMinimumWidth((int)(width * .38f));
                    manager.mDialogBody.setMinimumWidth((int)(width * .31f));
                    outer.setLayoutParams(op);
                    manager.mDialogBody.setLayoutParams(bp);
                }
            }
            manager.mDialogListRecycler.setVerticalScrollBarEnabled(true);
            manager.mDialogListRecycler.setScrollbarFadingEnabled(false);
            manager.mDialogListRecycler.setScrollBarSize(Math.max(3, (int)(heightScreen * .013f)));
            manager.mDialogListRecycler.setScrollBarStyle(View.SCROLLBARS_INSIDE_INSET);
            if (!isList) return;
            // Meça uma linha real do adaptador sem bind: bind pode chamar callbacks de seleção.
            DialogAdapter.ViewHolder holder = (DialogAdapter.ViewHolder) manager.mListAdapter.onCreateViewHolder(manager.mDialogListRecycler, 0);
            View row = holder.getMView();
            int measure = View.MeasureSpec.makeMeasureSpec(0, View.MeasureSpec.UNSPECIFIED);
            row.measure(measure, measure);
            int rowHeight = row.getMeasuredHeight();
            int headerHeight = 0;
            if (style == 5) {
                View header = find(root, "dialog_tablist_row");
                if (header != null) {
                    header.measure(measure, measure);
                    headerHeight = header.getMeasuredHeight();
                }
                if (headerHeight <= 0 && manager.mDialogTabField[0] != null) {
                    TextView text = manager.mDialogTabField[0];
                    headerHeight = text.getLineHeight() + text.getPaddingTop() + text.getPaddingBottom();
                }
            }
            int extras = 0;
            ViewGroup.LayoutParams rp = manager.mDialogListRecycler.getLayoutParams();
            if (rp instanceof ViewGroup.MarginLayoutParams) {
                ViewGroup.MarginLayoutParams margins = (ViewGroup.MarginLayoutParams) rp;
                extras = margins.topMargin + margins.bottomMargin;
            }
            int height = listHeight(rowHeight, manager.mListAdapter.getItemCount(), headerHeight, extras, heightScreen);
            if (height <= 0) return; // fallback ao layout anterior se a medição não estiver disponível
            View list = manager.mDialogListLayout;
            ViewGroup.LayoutParams lp = list.getLayoutParams();
            if (lp instanceof ConstraintLayout.LayoutParams) {
                ConstraintLayout.LayoutParams clp = (ConstraintLayout.LayoutParams)lp;
                clp.matchConstraintMinHeight = 0;
                clp.matchConstraintMaxHeight = 0;
            }
            lp.height = height;
            list.setLayoutParams(lp);
        } catch (RuntimeException e) {
            Log.w("ImperioDialog", "Layout ajustado indisponível; usando layout anterior", e);
        }
    }
}
