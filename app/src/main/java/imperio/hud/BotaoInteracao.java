package imperio.hud;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.os.SystemClock;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import java.io.InputStream;

/** Botão contextual do Império. Não é instalado automaticamente no APK.
 * As atualizações e o ciclo de vida devem ocorrer na thread principal.
 */
public final class BotaoInteracao extends View {
    public interface Enviar { boolean executar(int acao); }
    private final FrameLayout parent;
    private final Enviar enviar;
    private final Paint forma = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Paint texto = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final OnLayoutChangeListener aoRedimensionar;
    private InteracaoHud.Acao estado;
    private Bitmap porta;
    private boolean hudVisivel, pressionado;
    private int raio;
    private long ultimoToque;

    public BotaoInteracao(Context context, FrameLayout parent, Enviar enviar) {
        super(context);
        if(parent==null || enviar==null) throw new IllegalArgumentException();
        this.parent=parent;this.enviar=enviar;
        setVisibility(GONE);
        setContentDescription("Interagir");
        try(InputStream in=context.getAssets().open("bc_hud/acao_porta.png")) {
            porta=BitmapFactory.decodeStream(in);
        } catch(Exception ignorado) { porta=null; }
        parent.addView(this,new FrameLayout.LayoutParams(1,1));
        aoRedimensionar=(v,l,t,r,b,ol,ot,or,ob)-> reposicionar();
        parent.addOnLayoutChangeListener(aoRedimensionar);
        reposicionar();
    }
    private void reposicionar() {
        int w=parent.getWidth(), h=parent.getHeight(); if(w<=0 || h<=0) return;
        raio=Math.max(1,Math.round(w*21f/640f));
        int largura=Math.round(4.6f*raio), altura=Math.round(3.5f*raio);
        FrameLayout.LayoutParams lp=(FrameLayout.LayoutParams)getLayoutParams();
        lp.width=largura;lp.height=altura;
        lp.leftMargin=Math.round(w*497f/640f-largura/2f);
        lp.topMargin=Math.round(h*229f/448f-raio);
        setLayoutParams(lp);invalidate();
    }
    public void atualizar(InteracaoHud.Acao estado, boolean hudVisivel) {
        this.estado=estado;this.hudVisivel=hudVisivel;
        setVisibility(hudVisivel && estado!=null && estado.visivel ? VISIBLE : GONE);
        if(estado!=null && !estado.legenda.isEmpty()) setContentDescription(estado.legenda.equals("IC_ACOES")?"Pressione para ações":estado.legenda);
        invalidate();
    }
    public void remover() {
        parent.removeOnLayoutChangeListener(aoRedimensionar);
        if(getParent() instanceof ViewGroup)((ViewGroup)getParent()).removeView(this);
        if(porta!=null) { porta.recycle();porta=null; }
    }
    @Override protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        if(!hudVisivel || estado==null || !estado.visivel || raio<=0) return;
        float r=raio, x=getWidth()/2f, y=r;
        if("IC_ACOES".equals(estado.legenda)) {
            forma.setStyle(Paint.Style.FILL);forma.setColor(0xe609241b);
            canvas.drawCircle(x,y,0.93f*r,forma);
            forma.setStyle(Paint.Style.STROKE);forma.setStrokeWidth(Math.max(1f,0.045f*r));forma.setColor(0xffe2e8e4);
            canvas.drawCircle(x,y,0.93f*r,forma);forma.setStyle(Paint.Style.FILL);
            texto.setColor(0xffffffff);texto.setFakeBoldText(true);texto.setTextAlign(Paint.Align.CENTER);
            texto.setShadowLayer(2f,0f,1f,0xff000000);texto.setTextSize(Math.max(8f,0.36f*r));
            canvas.drawText("Pressione",x,y-0.04f*r,texto);texto.setTextSize(Math.max(7f,0.23f*r));
            canvas.drawText("para ações",x,y+0.28f*r,texto);
        } else {
            forma.setColor(0xffffffff);forma.setStyle(Paint.Style.FILL);
            if(porta!=null && !porta.isRecycled()) canvas.drawBitmap(porta,null,new RectF(x-r,y-r,x+r,y+r),forma);
            else { forma.setColor(0xe609241b);canvas.drawCircle(x,y,r*0.93f,forma); }
            texto.setColor(0xffffffff);texto.setTextAlign(Paint.Align.CENTER);texto.setFakeBoldText(true);
            texto.setTextSize(Math.max(10f,0.37f*r));texto.setShadowLayer(3f,0f,1f,0xff000000);
            canvas.drawText(estado.legenda,x,r*2.48f,texto);
        }
    }
    @Override public boolean onTouchEvent(MotionEvent e) {
        if(getVisibility()!=VISIBLE || estado==null) return false;
        float x=e.getX()-getWidth()/2f, y=e.getY()-raio;
        boolean dentro=x*x+y*y <= raio*raio*1.35f*1.35f ||
                (e.getY()>raio && e.getY()<getHeight() && Math.abs(x)<getWidth()*0.42f);
        switch(e.getActionMasked()) {
            case MotionEvent.ACTION_DOWN: pressionado=dentro;return dentro;
            case MotionEvent.ACTION_UP:
                boolean clique=pressionado && dentro;pressionado=false;
                if(clique) performClick();return true;
            case MotionEvent.ACTION_CANCEL: pressionado=false;return true;
            default:return pressionado;
        }
    }
    @Override public boolean performClick() {
        super.performClick();
        if(estado==null || !hudVisivel || !estado.visivel) return false;
        int acao=indice(estado.comando);if(acao<0)return false;
        long agora=SystemClock.uptimeMillis(); if(ultimoToque!=0 && agora-ultimoToque<650L)return false;
        if(!enviar.executar(acao)) return false;
        ultimoToque=agora;return true;
    }
    static int indice(String comando) {
        if("/entrar".equals(comando))return 1;
        if("/sair".equals(comando))return 2;
        if("/interagir".equals(comando))return 3;
        if("/obraacao".equals(comando))return 4;
        if("/mercadoace".equals(comando))return 9;
        return -1;
    }
}
