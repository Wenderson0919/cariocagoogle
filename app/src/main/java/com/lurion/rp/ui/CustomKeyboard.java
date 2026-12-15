package com.nexion.online.ui;

import android.app.Activity;
import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.graphics.drawable.GradientDrawable;
import android.text.Editable;
import android.text.InputType;
import android.text.TextWatcher;
import android.util.DisplayMetrics;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputMethodManager;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import androidx.core.view.ViewCompat;
import androidx.core.view.WindowInsetsCompat;

import com.joom.paranoid.Obfuscate;

import org.json.JSONArray;

import java.util.ArrayList;

@Obfuscate
public class CustomKeyboard {

    public interface InputListener {
        void OnInputEnd(String str);
    }

    private static final String PREFS_NAME = "carioca_chat_prefs";
    private static final String KEY_SAVED_NOTES = "saved_notes_v1";
    private static final String KEY_HISTORY = "chat_history_v1";
    private static final int MAX_HISTORY = 30;
    private static final int MAX_SAVED_NOTES = 25;

    private final Activity mContext;
    private final SharedPreferences mPrefs;

    private FrameLayout mOverlayRoot;
    private LinearLayout mChatContainer;
    private EditText mInputEt;
    private LinearLayout mChipsRow;
    private LinearLayout mNotesPanel;
    private LinearLayout mNotesListContainer;
    private TextView mNotesEmptyLabel;

    private boolean mIsShowing = false;
    private boolean mNotesOpen = false;
    private boolean mSuppressHistoryReset = false;
    private String mDraftInput = "";
    private int mKeyboardOffset = 0;

    private final ArrayList<String> mInputHistory = new ArrayList<>();
    private final ArrayList<String> mSavedNotes = new ArrayList<>();
    // -1 significa rascunho atual; 0 = última mensagem enviada; 1 = penúltima, etc.
    private int mHistoryIndex = -1;

    public boolean IsShowing() {
        return mIsShowing;
    }

    public CustomKeyboard(Activity act) {
        mContext = act;
        mPrefs = mContext.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE);
        loadPersistedData();
        buildUi();
        HideInputLayout();
    }

    private int dp(float value) {
        return Math.round(TypedValue.applyDimension(
                TypedValue.COMPLEX_UNIT_DIP, value, mContext.getResources().getDisplayMetrics()));
    }

    private void loadPersistedData() {
        mInputHistory.clear();
        mSavedNotes.clear();
        try {
            String histJson = mPrefs.getString(KEY_HISTORY, "[]");
            JSONArray arr = new JSONArray(histJson);
            for (int i = 0; i < arr.length() && i < MAX_HISTORY; i++) {
                String s = arr.optString(i, "");
                if (!s.isEmpty()) mInputHistory.add(s);
            }
        } catch (Exception ignored) {}

        try {
            String notesJson = mPrefs.getString(KEY_SAVED_NOTES, null);
            if (notesJson == null) {
                mSavedNotes.add("/gps");
                mSavedNotes.add("/ajuda");
                mSavedNotes.add("/rg");
            } else {
                JSONArray arr = new JSONArray(notesJson);
                for (int i = 0; i < arr.length() && i < MAX_SAVED_NOTES; i++) {
                    String s = arr.optString(i, "");
                    if (!s.isEmpty()) mSavedNotes.add(s);
                }
            }
        } catch (Exception ignored) {}
    }

    private void persistHistory() {
        try {
            JSONArray arr = new JSONArray();
            for (int i = 0; i < mInputHistory.size() && i < MAX_HISTORY; i++) {
                arr.put(mInputHistory.get(i));
            }
            mPrefs.edit().putString(KEY_HISTORY, arr.toString()).apply();
        } catch (Exception ignored) {}
    }

    private void persistNotes() {
        try {
            JSONArray arr = new JSONArray();
            for (int i = 0; i < mSavedNotes.size() && i < MAX_SAVED_NOTES; i++) {
                arr.put(mSavedNotes.get(i));
            }
            mPrefs.edit().putString(KEY_SAVED_NOTES, arr.toString()).apply();
        } catch (Exception ignored) {}
    }

    private void buildUi() {
        // Camada fullscreen transparente para fechar o chat ao tocar fora
        mOverlayRoot = new FrameLayout(mContext);
        mOverlayRoot.setBackgroundColor(Color.TRANSPARENT);
        mOverlayRoot.setVisibility(View.GONE);
        mOverlayRoot.setClickable(true);
        mOverlayRoot.setOnClickListener(v -> HideInputLayout());

        mChatContainer = new LinearLayout(mContext);
        mChatContainer.setOrientation(LinearLayout.VERTICAL);
        mChatContainer.setClickable(true);
        mChatContainer.setOnClickListener(v -> {}); // consome clique interno

        // Barra principal arredondada (idêntica ao vídeo: campo à esquerda + bloco de 3 botões à direita)
        LinearLayout inputBar = new LinearLayout(mContext);
        inputBar.setOrientation(LinearLayout.HORIZONTAL);
        inputBar.setGravity(Gravity.CENTER_VERTICAL);
        GradientDrawable barBg = new GradientDrawable();
        barBg.setColor(Color.argb(214, 20, 25, 32));
        barBg.setCornerRadius(dp(7));
        barBg.setStroke(dp(1), Color.argb(45, 255, 255, 255));
        inputBar.setBackground(barBg);

        mInputEt = new EditText(mContext);
        mInputEt.setBackgroundColor(Color.TRANSPARENT);
        mInputEt.setTextColor(Color.rgb(244, 247, 252));
        mInputEt.setHintTextColor(Color.rgb(148, 157, 170));
        mInputEt.setHint("Sua mensagem...");
        mInputEt.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13.5f);
        mInputEt.setSingleLine(true);
        mInputEt.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        mInputEt.setImeOptions(EditorInfo.IME_ACTION_SEND | EditorInfo.IME_FLAG_NO_EXTRACT_UI);
        mInputEt.setPadding(dp(12), dp(6), dp(8), dp(6));

        LinearLayout.LayoutParams etLp = new LinearLayout.LayoutParams(
                0, dp(38), 1.0f);
        inputBar.addView(mInputEt, etLp);

        // Bloco escuro à direita com os 3 ícones: Salvos/Anotações, Seta Cima (^), Seta Baixo (v)
        LinearLayout actionsBox = new LinearLayout(mContext);
        actionsBox.setOrientation(LinearLayout.HORIZONTAL);
        actionsBox.setGravity(Gravity.CENTER_VERTICAL);
        GradientDrawable actionsBg = new GradientDrawable();
        actionsBg.setColor(Color.argb(235, 11, 15, 20));
        float r = dp(7);
        actionsBg.setCornerRadii(new float[]{0, 0, r, r, r, r, 0, 0});
        actionsBox.setBackground(actionsBg);

        IconButton btnNotes = new IconButton(mContext, IconButton.TYPE_CLIPBOARD);
        btnNotes.setContentDescription("Comandos e anotações salvos");
        btnNotes.setOnClickListener(v -> toggleNotesPanel());

        IconButton btnUp = new IconButton(mContext, IconButton.TYPE_ARROW_UP);
        btnUp.setContentDescription("Mensagem anterior");
        btnUp.setOnClickListener(v -> navigateHistoryUp());

        IconButton btnDown = new IconButton(mContext, IconButton.TYPE_ARROW_DOWN);
        btnDown.setContentDescription("Próxima mensagem");
        btnDown.setOnClickListener(v -> navigateHistoryDown());

        LinearLayout.LayoutParams btnLp = new LinearLayout.LayoutParams(dp(36), dp(38));
        actionsBox.addView(btnNotes, btnLp);
        actionsBox.addView(btnUp, new LinearLayout.LayoutParams(dp(36), dp(38)));
        actionsBox.addView(btnDown, new LinearLayout.LayoutParams(dp(36), dp(38)));

        inputBar.addView(actionsBox, new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, dp(38)));

        mChatContainer.addView(inputBar, new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));

        // Linha de atalhos rápidos abaixo da barra: /me, /try, /do
        HorizontalScrollView chipsScroll = new HorizontalScrollView(mContext);
        chipsScroll.setHorizontalScrollBarEnabled(false);
        mChipsRow = new LinearLayout(mContext);
        mChipsRow.setOrientation(LinearLayout.HORIZONTAL);
        mChipsRow.setGravity(Gravity.CENTER_VERTICAL);
        addQuickChip("/me");
        addQuickChip("/try");
        addQuickChip("/do");
        chipsScroll.addView(mChipsRow);

        LinearLayout.LayoutParams chipsLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        chipsLp.topMargin = dp(6);
        mChatContainer.addView(chipsScroll, chipsLp);

        // Painel expansível de Comandos / Anotações Salvos
        buildNotesPanel();
        LinearLayout.LayoutParams notesLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        notesLp.topMargin = dp(6);
        mChatContainer.addView(mNotesPanel, notesLp);

        FrameLayout.LayoutParams containerParams = new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        containerParams.gravity = Gravity.TOP | Gravity.START;
        mOverlayRoot.addView(mChatContainer, containerParams);

        mContext.addContentView(mOverlayRoot, new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));

        ViewCompat.setOnApplyWindowInsetsListener(mInputEt, (v, insets) -> {
            int imeHeight = insets.getInsets(WindowInsetsCompat.Type.ime()).bottom;
            setKeyboardOffsetNative(Math.max(0, imeHeight));
            updateChatContainerLayout();
            return insets;
        });

        mInputEt.addTextChangedListener(new TextWatcher() {
            @Override
            public void beforeTextChanged(CharSequence s, int start, int count, int after) {}

            @Override
            public void onTextChanged(CharSequence s, int start, int before, int count) {}

            @Override
            public void afterTextChanged(Editable s) {
                String current = s != null ? s.toString() : "";
                if (!mSuppressHistoryReset) {
                    mDraftInput = current;
                    mHistoryIndex = -1;
                }
                try {
                    ((com.nexion.online.SAMP) mContext).updateKeyboardInput(current);
                } catch (Exception ignored) {}
            }
        });

        mInputEt.setOnEditorActionListener((textView, actionId, keyEvent) -> {
            boolean isEnterKey = keyEvent != null
                    && keyEvent.getKeyCode() == KeyEvent.KEYCODE_ENTER
                    && keyEvent.getAction() == KeyEvent.ACTION_DOWN;
            if (actionId == EditorInfo.IME_ACTION_SEND
                    || actionId == EditorInfo.IME_ACTION_DONE
                    || actionId == EditorInfo.IME_ACTION_NEXT
                    || isEnterKey) {
                submitCurrentInput();
                return true;
            }
            return false;
        });

        mInputEt.setOnKeyListener((v, keyCode, event) -> {
            if (event != null && event.getAction() == KeyEvent.ACTION_DOWN) {
                if (keyCode == KeyEvent.KEYCODE_BACK) {
                    HideInputLayout();
                    return true;
                }
                if (keyCode == KeyEvent.KEYCODE_DPAD_UP) {
                    navigateHistoryUp();
                    return true;
                }
                if (keyCode == KeyEvent.KEYCODE_DPAD_DOWN) {
                    navigateHistoryDown();
                    return true;
                }
            }
            return false;
        });
    }

    private void addQuickChip(final String command) {
        TextView chip = new TextView(mContext);
        chip.setText(command);
        chip.setTextColor(Color.rgb(240, 243, 248));
        chip.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12.5f);
        chip.setPadding(dp(11), dp(5), dp(11), dp(5));

        GradientDrawable bg = new GradientDrawable();
        bg.setColor(Color.argb(198, 20, 25, 32));
        bg.setCornerRadius(dp(5));
        bg.setStroke(dp(1), Color.argb(38, 255, 255, 255));
        chip.setBackground(bg);

        chip.setOnClickListener(v -> {
            String text = command + " ";
            setInputText(text, false);
            requestFocusAndKeyboard();
        });

        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        lp.rightMargin = dp(6);
        mChipsRow.addView(chip, lp);
    }

    private void buildNotesPanel() {
        mNotesPanel = new LinearLayout(mContext);
        mNotesPanel.setOrientation(LinearLayout.VERTICAL);
        mNotesPanel.setVisibility(View.GONE);
        mNotesPanel.setPadding(dp(10), dp(8), dp(10), dp(8));

        GradientDrawable panelBg = new GradientDrawable();
        panelBg.setColor(Color.argb(232, 14, 18, 24));
        panelBg.setCornerRadius(dp(7));
        panelBg.setStroke(dp(1), Color.argb(55, 255, 255, 255));
        mNotesPanel.setBackground(panelBg);

        // Cabeçalho: título + botão "+ Salvar texto atual"
        LinearLayout header = new LinearLayout(mContext);
        header.setOrientation(LinearLayout.HORIZONTAL);
        header.setGravity(Gravity.CENTER_VERTICAL);

        TextView title = new TextView(mContext);
        title.setText("Comandos e Anotações Salvos");
        title.setTextColor(Color.rgb(225, 232, 242));
        title.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f);
        header.addView(title, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1.0f));

        TextView saveBtn = new TextView(mContext);
        saveBtn.setText("+ Salvar atual");
        saveBtn.setTextColor(Color.WHITE);
        saveBtn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f);
        saveBtn.setPadding(dp(10), dp(4), dp(10), dp(4));
        GradientDrawable saveBg = new GradientDrawable();
        saveBg.setColor(Color.rgb(42, 138, 76));
        saveBg.setCornerRadius(dp(5));
        saveBtn.setBackground(saveBg);
        saveBtn.setOnClickListener(v -> saveCurrentInputAsNote());
        header.addView(saveBtn);

        mNotesPanel.addView(header, new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));

        mNotesEmptyLabel = new TextView(mContext);
        mNotesEmptyLabel.setText("Digite um comando ou anotação acima e toque em '+ Salvar atual'.");
        mNotesEmptyLabel.setTextColor(Color.rgb(150, 160, 174));
        mNotesEmptyLabel.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f);
        mNotesEmptyLabel.setPadding(0, dp(6), 0, dp(2));
        mNotesPanel.addView(mNotesEmptyLabel);

        ScrollView scroll = new ScrollView(mContext);
        mNotesListContainer = new LinearLayout(mContext);
        mNotesListContainer.setOrientation(LinearLayout.VERTICAL);
        scroll.addView(mNotesListContainer);

        LinearLayout.LayoutParams scrollLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, dp(110));
        scrollLp.topMargin = dp(6);
        mNotesPanel.addView(scroll, scrollLp);

        refreshNotesList();
    }

    private void toggleNotesPanel() {
        mNotesOpen = !mNotesOpen;
        mNotesPanel.setVisibility(mNotesOpen ? View.VISIBLE : View.GONE);
        if (mNotesOpen) refreshNotesList();
    }

    private void saveCurrentInputAsNote() {
        Editable ed = mInputEt.getText();
        String text = ed != null ? ed.toString().trim() : "";
        if (text.isEmpty()) return;

        mSavedNotes.remove(text);
        mSavedNotes.add(0, text);
        while (mSavedNotes.size() > MAX_SAVED_NOTES) {
            mSavedNotes.remove(mSavedNotes.size() - 1);
        }
        persistNotes();
        refreshNotesList();
    }

    private void refreshNotesList() {
        if (mNotesListContainer == null) return;
        mNotesListContainer.removeAllViews();
        mNotesEmptyLabel.setVisibility(mSavedNotes.isEmpty() ? View.VISIBLE : View.GONE);

        for (int i = 0; i < mSavedNotes.size(); i++) {
            final String item = mSavedNotes.get(i);
            LinearLayout row = new LinearLayout(mContext);
            row.setOrientation(LinearLayout.HORIZONTAL);
            row.setGravity(Gravity.CENTER_VERTICAL);
            row.setPadding(dp(8), dp(5), dp(6), dp(5));

            GradientDrawable rowBg = new GradientDrawable();
            rowBg.setColor(Color.argb(175, 28, 35, 45));
            rowBg.setCornerRadius(dp(5));
            row.setBackground(rowBg);

            TextView textTv = new TextView(mContext);
            textTv.setText(item);
            textTv.setTextColor(Color.rgb(242, 246, 252));
            textTv.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12.5f);
            textTv.setSingleLine(true);
            textTv.setOnClickListener(v -> {
                String insert = item.startsWith("/") && !item.contains(" ") ? item + " " : item;
                setInputText(insert, false);
                mNotesOpen = false;
                mNotesPanel.setVisibility(View.GONE);
                requestFocusAndKeyboard();
            });
            row.addView(textTv, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1.0f));

            TextView delTv = new TextView(mContext);
            delTv.setText("✕");
            delTv.setTextColor(Color.rgb(235, 110, 110));
            delTv.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13f);
            delTv.setPadding(dp(8), dp(2), dp(6), dp(2));
            delTv.setOnClickListener(v -> {
                mSavedNotes.remove(item);
                persistNotes();
                refreshNotesList();
            });
            row.addView(delTv);

            LinearLayout.LayoutParams rowLp = new LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            rowLp.bottomMargin = dp(4);
            mNotesListContainer.addView(row, rowLp);
        }
    }

    private void navigateHistoryUp() {
        if (mInputHistory.isEmpty()) return;
        if (mHistoryIndex < mInputHistory.size() - 1) {
            mHistoryIndex++;
        }
        setInputText(mInputHistory.get(mHistoryIndex), true);
    }

    private void navigateHistoryDown() {
        if (mHistoryIndex <= -1) return;
        mHistoryIndex--;
        if (mHistoryIndex < 0) {
            setInputText(mDraftInput != null ? mDraftInput : "", true);
        } else {
            setInputText(mInputHistory.get(mHistoryIndex), true);
        }
    }

    private void setInputText(String text, boolean fromHistory) {
        mSuppressHistoryReset = fromHistory;
        mInputEt.setText(text);
        mInputEt.setSelection(mInputEt.getText().length());
        mSuppressHistoryReset = false;
    }

    private void submitCurrentInput() {
        Editable editableText = mInputEt.getText();
        String str = editableText != null ? editableText.toString().trim() : "";
        mInputEt.setText("");
        mDraftInput = "";
        mHistoryIndex = -1;
        if (!str.isEmpty()) {
            OnInputEnd(str);
        } else {
            HideInputLayout();
        }
    }

    private void updateChatContainerLayout() {
        if (mChatContainer == null) return;
        DisplayMetrics dm = mContext.getResources().getDisplayMetrics();
        int screenW = dm.widthPixels;
        int screenH = dm.heightPixels;
        if (screenW <= 0 || screenH <= 0) return;

        // Alinha com o chat do SA-MP (x ≈ 125/640 = 19.5%, largura ≈ 56% da tela)
        int leftMargin = Math.round(screenW * 0.21f);
        int barWidth = Math.round(screenW * 0.56f);
        int maxBarWidth = Math.max(dp(260), screenW - leftMargin - dp(16));
        barWidth = Math.min(barWidth, maxBarWidth);

        // Posiciona logo abaixo das 5 linhas do chat (~25% da tela), garantindo que fique acima do teclado
        int desiredTop = Math.round(screenH * 0.255f);
        int availableAboveIme = screenH - mKeyboardOffset - dp(92);
        int topMargin = Math.max(dp(12), Math.min(desiredTop, availableAboveIme));

        FrameLayout.LayoutParams lp = (FrameLayout.LayoutParams) mChatContainer.getLayoutParams();
        lp.width = barWidth;
        lp.leftMargin = leftMargin;
        lp.topMargin = topMargin;
        mChatContainer.setLayoutParams(lp);
    }

    private void requestFocusAndKeyboard() {
        mInputEt.requestFocus();
        mInputEt.setFocusable(true);
        mInputEt.setFocusableInTouchMode(true);
        mInputEt.post(() -> {
            InputMethodManager imm = (InputMethodManager) mContext.getSystemService(Context.INPUT_METHOD_SERVICE);
            if (imm != null) {
                imm.showSoftInput(mInputEt, InputMethodManager.SHOW_IMPLICIT);
            }
        });
    }

    public void onHeightChanged(int height) {
        if (height > 0) {
            mKeyboardOffset = height;
            updateChatContainerLayout();
        }
    }

    public void ShowInputLayout() {
        mIsShowing = true;
        mNotesOpen = false;
        mHistoryIndex = -1;
        if (mNotesPanel != null) mNotesPanel.setVisibility(View.GONE);

        updateChatContainerLayout();
        mOverlayRoot.setVisibility(View.VISIBLE);
        setInputText(mDraftInput != null ? mDraftInput : "", false);

        mInputEt.requestFocus();
        mInputEt.setFocusable(true);
        mInputEt.setFocusableInTouchMode(true);
        mInputEt.requestFocusFromTouch();

        mInputEt.postDelayed(() -> {
            InputMethodManager imm = (InputMethodManager) mContext.getSystemService(Context.INPUT_METHOD_SERVICE);
            if (imm != null) {
                imm.showSoftInput(mInputEt, InputMethodManager.SHOW_FORCED);
            }
            mInputEt.postDelayed(() -> {
                if (mKeyboardOffset == 0 && mIsShowing) {
                    int screenHeight = mContext.getResources().getDisplayMetrics().heightPixels;
                    setKeyboardOffsetNative((int) (screenHeight * 0.38f));
                    updateChatContainerLayout();
                }
            }, 400);
        }, 120);
    }

    public void HideInputLayout() {
        mHistoryIndex = -1;
        mNotesOpen = false;
        mKeyboardOffset = 0;

        if (mInputEt != null && mInputEt.getEditableText() != null) {
            mDraftInput = mInputEt.getEditableText().toString();
        }
        if (mNotesPanel != null) {
            mNotesPanel.setVisibility(View.GONE);
        }

        if (mContext.getCurrentFocus() != null) {
            InputMethodManager imm = (InputMethodManager) mContext.getSystemService(Context.INPUT_METHOD_SERVICE);
            if (imm != null) {
                imm.hideSoftInputFromWindow(mContext.getCurrentFocus().getWindowToken(), 0);
            }
        }
        if (mOverlayRoot != null) {
            mOverlayRoot.setVisibility(View.GONE);
        }

        setKeyboardOffsetNative(0);
        try {
            ((com.nexion.online.SAMP) mContext).updateKeyboardInput("");
        } catch (Exception ignored) {}

        mIsShowing = false;
    }

    private void setKeyboardOffsetNative(int offset) {
        mKeyboardOffset = offset;
        try {
            ((com.nexion.online.SAMP) mContext).setKeyboardOffset(offset);
        } catch (Exception ignored) {}
    }

    private void OnInputEnd(String str) {
        if (str != null && !str.isEmpty()) {
            mInputHistory.remove(str);
            mInputHistory.add(0, str);
            while (mInputHistory.size() > MAX_HISTORY) {
                mInputHistory.remove(mInputHistory.size() - 1);
            }
            persistHistory();
        }

        InputListener listener = (InputListener) mContext;
        listener.OnInputEnd(str);
    }

    /** Botão vetorial nítido para os 3 ícones da barra de chat (Anotações, Seta Cima, Seta Baixo). */
    private static final class IconButton extends View {
        static final int TYPE_CLIPBOARD = 0;
        static final int TYPE_ARROW_UP = 1;
        static final int TYPE_ARROW_DOWN = 2;

        private final int type;
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Path path = new Path();
        private final RectF rect = new RectF();

        IconButton(Context context, int type) {
            super(context);
            this.type = type;
            setClickable(true);
            setFocusable(true);
        }

        @Override
        protected void onDraw(Canvas canvas) {
            super.onDraw(canvas);
            float w = getWidth();
            float h = getHeight();
            float cx = w * 0.5f;
            float cy = h * 0.5f;
            float s = Math.min(w, h);

            paint.reset();
            paint.setAntiAlias(true);
            paint.setColor(Color.rgb(240, 244, 250));
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeCap(Paint.Cap.ROUND);
            paint.setStrokeJoin(Paint.Join.ROUND);

            if (type == TYPE_CLIPBOARD) {
                float bw = s * 0.34f;
                float bh = s * 0.42f;
                paint.setStrokeWidth(s * 0.055f);
                rect.set(cx - bw * 0.5f, cy - bh * 0.44f, cx + bw * 0.5f, cy + bh * 0.56f);
                canvas.drawRoundRect(rect, s * 0.06f, s * 0.06f, paint);

                // Clipe superior
                rect.set(cx - bw * 0.24f, cy - bh * 0.56f, cx + bw * 0.24f, cy - bh * 0.34f);
                paint.setStyle(Paint.Style.FILL);
                canvas.drawRoundRect(rect, s * 0.04f, s * 0.04f, paint);

                // 3 linhas de anotação internas
                paint.setStyle(Paint.Style.STROKE);
                paint.setStrokeWidth(s * 0.045f);
                float lx1 = cx - bw * 0.26f;
                float lx2 = cx + bw * 0.26f;
                canvas.drawLine(lx1, cy - bh * 0.10f, lx2, cy - bh * 0.10f, paint);
                canvas.drawLine(lx1, cy + bh * 0.12f, lx2, cy + bh * 0.12f, paint);
                canvas.drawLine(lx1, cy + bh * 0.34f, cx + bw * 0.08f, cy + bh * 0.34f, paint);
            } else {
                paint.setStrokeWidth(s * 0.065f);
                float aw = s * 0.17f;
                float ah = s * 0.10f;
                path.reset();
                if (type == TYPE_ARROW_UP) {
                    path.moveTo(cx - aw, cy + ah * 0.5f);
                    path.lineTo(cx, cy - ah * 0.8f);
                    path.lineTo(cx + aw, cy + ah * 0.5f);
                } else {
                    path.moveTo(cx - aw, cy - ah * 0.5f);
                    path.lineTo(cx, cy + ah * 0.8f);
                    path.lineTo(cx + aw, cy - ah * 0.5f);
                }
                canvas.drawPath(path, paint);
            }
        }
    }
}
