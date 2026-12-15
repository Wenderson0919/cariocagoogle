package imperio.hud;

import android.animation.Animator;
import android.animation.AnimatorListenerAdapter;
import android.animation.ValueAnimator;
import android.app.Activity;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.media.AudioAttributes;
import android.media.SoundPool;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import com.nexion.online.R;
import java.text.NumberFormat;
import java.util.Locale;

/** Notificacao local, sem interacao e sem modificar o dinheiro do jogador. */
final class DinheiroAviso extends View {
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final NumberFormat formato = NumberFormat.getIntegerInstance(new Locale("pt", "BR"));
    private final SoundPool sons;
    private int entrada, saida;
    private boolean entradaPronta, saidaPronta, encerrado;
    private ValueAnimator animacao;
    private int stream;
    private String texto = "";
    private int cor;
    private float progresso;
    private static final long DURACAO = 3000L;

    DinheiroAviso(Activity activity, ViewGroup parent) {
        super(activity);
        setClickable(false);
        setFocusable(false);
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
        setVisibility(INVISIBLE);
        setElevation(100f * getResources().getDisplayMetrics().density);
        paint.setTypeface(getResources().getFont(R.font.icorig_visby_round_cf_extra_bold));
        paint.setFakeBoldText(true);
        paint.setTextAlign(Paint.Align.CENTER);
        paint.setStrokeJoin(Paint.Join.ROUND);
        parent.addView(this, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));
        AudioAttributes atributos = new AudioAttributes.Builder()
                .setUsage(AudioAttributes.USAGE_GAME)
                .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION).build();
        sons = new SoundPool.Builder().setMaxStreams(1).setAudioAttributes(atributos).build();
        sons.setOnLoadCompleteListener((pool, id, status) -> {
            if (encerrado || status != 0) return;
            if (id == entrada) entradaPronta = true;
            if (id == saida) saidaPronta = true;
        });
        entrada = sons.load(activity, R.raw.carioca_dinheiro_entrada, 1);
        saida = sons.load(activity, R.raw.carioca_dinheiro_saida, 1);
    }

    void exibir(long delta) {
        if (encerrado || delta == 0) return;
        ocultar();
        boolean positivo = delta > 0;
        texto = (positivo ? "+ R$ " : "- R$ ") + formato.format(Math.abs(delta));
        cor = positivo ? 0xFF36EF45 : 0xFFFF3535;
        progresso = 0f;
        setVisibility(VISIBLE);
        invalidate();
        if (positivo ? entradaPronta : saidaPronta)
            stream = sons.play(positivo ? entrada : saida, 0.85f, 0.85f, 1, 0, 1f);
        animacao = ValueAnimator.ofFloat(0f, 1f);
        animacao.setDuration(DURACAO);
        animacao.setInterpolator(new android.view.animation.LinearInterpolator());
        animacao.addUpdateListener(a -> { progresso = (float)a.getAnimatedValue(); invalidate(); });
        animacao.addListener(new AnimatorListenerAdapter() {
            @Override public void onAnimationEnd(Animator a) {
                if (animacao == a) { animacao = null; setVisibility(INVISIBLE); }
            }
        });
        animacao.start();
    }

    private static float limitar(float n) { return Math.max(0f, Math.min(1f, n)); }
    private static float suave(float n) { n=limitar(n); return n*n*(3f-2f*n); }
    @Override protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        if (texto.isEmpty() || getHeight() == 0) return;
        float entrada = suave(progresso / 0.10f);
        float saida = suave((progresso - 0.72f) / 0.28f);
        float escala = 0.72f + 0.28f*entrada;
        // Pequeno pop na entrada, depois subida e fade suaves.
        escala += 0.10f*(float)Math.sin(Math.PI*limitar(progresso/0.16f));
        int alpha = Math.round(255f * entrada * (1f-saida));
        float tamanho = getHeight()*0.076f*escala;
        paint.setTextSize(tamanho);
        float largura = paint.measureText(texto);
        if (largura > getWidth()*0.85f) paint.setTextSize(tamanho*(getWidth()*0.85f)/largura);
        float x = getWidth()*0.5f;
        float y = getHeight()*(0.86f + 0.045f*(1f-entrada) - 0.07f*saida);
        paint.setColor(Color.BLACK);
        paint.setAlpha(alpha);
        paint.setStyle(Paint.Style.STROKE);
        paint.setStrokeWidth(Math.max(2f, paint.getTextSize()*0.13f));
        canvas.drawText(texto,x,y,paint);
        paint.setStyle(Paint.Style.FILL);
        paint.setColor(cor);
        paint.setAlpha(alpha);
        canvas.drawText(texto,x,y,paint);
    }

    void ocultar() {
        ValueAnimator atual = animacao;
        animacao = null;
        if (atual != null) { atual.removeAllListeners(); atual.removeAllUpdateListeners(); atual.cancel(); }
        if (stream != 0) { sons.stop(stream); stream = 0; }
        setVisibility(INVISIBLE);
    }
    void remover() {
        if (encerrado) return;
        encerrado = true;
        ocultar();
        sons.release();
        if (getParent() instanceof ViewGroup) ((ViewGroup)getParent()).removeView(this);
    }
}
