package imperio.hud;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RadialGradient;
import android.graphics.Shader;
import android.graphics.Typeface;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;

/** Protótipo inspirado nas bolhas do APK 3.37. Não é release nem prova visual. */
public final class BolhasChat {
    public interface Alternar { boolean recolher(boolean ocultar); }
    private final FrameLayout parent;
    private final Bubble seta, moeda;
    private final View.OnLayoutChangeListener aoMudar;
    private final Alternar alternar;
    private boolean recolhido;
    public BolhasChat(Context context, FrameLayout parent, Alternar alternar, Runnable abrirCoins) {
        if (context==null || parent==null || alternar==null || abrirCoins==null) throw new IllegalArgumentException();
        this.parent=parent;this.alternar=alternar;
        seta=new Bubble(context,false);moeda=new Bubble(context,true);
        seta.setVisibility(View.GONE);moeda.setVisibility(View.GONE);
        seta.setContentDescription("Ocultar chat");moeda.setContentDescription("Abrir loja Monarca Coins");
        seta.setOnClickListener(v -> {
            boolean novo=!recolhido;
            if (this.alternar.recolher(novo)) {
                recolhido=novo;seta.setContentDescription(novo?"Mostrar chat":"Ocultar chat");seta.invalidate();
            }
        });
        moeda.setOnClickListener(v -> abrirCoins.run());moeda.setFocusable(true);
        parent.addView(seta,new FrameLayout.LayoutParams(1,1));
        parent.addView(moeda,new FrameLayout.LayoutParams(1,1));
        aoMudar=(v,l,t,r,b,ol,ot,or,ob)->posicionar();
        parent.addOnLayoutChangeListener(aoMudar);parent.post(this::posicionar);
    }
    private static int clamp(int v,int a,int b) { return Math.max(a,Math.min(b,v)); }
    private void posicionar() {
        int w=parent.getWidth(),h=parent.getHeight();if(w<=0 || h<=0)return;
        float den=parent.getResources().getDisplayMetrics().density;
        int s=clamp(Math.round(.055f*h),Math.round(24*den),Math.round(36*den));
        int m=clamp(Math.round(.135f*h),Math.round(35*den),Math.round(72*den));
        colocar(seta,s,clamp(Math.round(.76f*w-s/2f),0,Math.max(0,w-s)),clamp(Math.round(.025f*h),0,Math.max(0,h-s)));
        colocar(moeda,m,clamp(Math.round(.92f*w-m/2f),0,Math.max(0,w-m)),clamp(Math.round(.09f*h),0,Math.max(0,h-m)));
    }
    private static void colocar(View v,int size,int x,int y) {
        FrameLayout.LayoutParams lp=(FrameLayout.LayoutParams)v.getLayoutParams();
        if(lp.width==size && lp.height==size && lp.leftMargin==x && lp.topMargin==y)return;
        lp.width=size;lp.height=size;lp.leftMargin=x;lp.topMargin=y;v.setLayoutParams(lp);
    }
    public void mostrar(boolean mostrar) { seta.setVisibility(mostrar?View.VISIBLE:View.GONE);moeda.setVisibility(mostrar?View.VISIBLE:View.GONE); }
    public void remover() {
        parent.removeOnLayoutChangeListener(aoMudar);
        if(seta.getParent() instanceof ViewGroup)((ViewGroup)seta.getParent()).removeView(seta);
        if(moeda.getParent() instanceof ViewGroup)((ViewGroup)moeda.getParent()).removeView(moeda);
    }
    private final class Bubble extends View {
        private final boolean coin;
        private final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
        Bubble(Context context,boolean coin) { super(context);this.coin=coin;setLayerType(View.LAYER_TYPE_SOFTWARE,null); }
        @Override protected void onDraw(Canvas canvas) {
            super.onDraw(canvas);
            float n=Math.min(getWidth(),getHeight()), x=getWidth()/2f,y=getHeight()/2f,r=.46f*n;
            p.reset();p.setAntiAlias(true);
            if(!coin) {
                p.setColor(Color.argb(170,0,0,0));p.setStyle(Paint.Style.FILL);canvas.drawCircle(x,y,r,p);
                p.setColor(Color.WHITE);p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(.085f*n);
                p.setStrokeCap(Paint.Cap.ROUND);p.setStrokeJoin(Paint.Join.ROUND);
                Path path=new Path();float dy=recolhido?-.09f*n:.09f*n;
                path.moveTo(x-.22f*n,y+dy);path.lineTo(x,y+(recolhido?.11f:-.11f)*n);path.lineTo(x+.22f*n,y+dy);
                canvas.drawPath(path,p);return;
            }
            float f=.025f*n;p.setShadowLayer(.035f*n,0,f,Color.argb(150,0,0,0));p.setColor(-12316315);canvas.drawCircle(x,y,r,p);p.clearShadowLayer();
            p.setShader(new RadialGradient(x-.17f*n,y-.2f*n,r*1.45f,new int[]{-4306689,-8511280,-11530093},null,Shader.TileMode.CLAMP));
            float r2=r*.91f;canvas.drawCircle(x,y,r2,p);p.setShader(null);p.setColor(-12842398);p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(f);canvas.drawCircle(x,y,r2,p);
            p.setStyle(Paint.Style.FILL);p.setTypeface(Typeface.create(Typeface.SERIF,Typeface.BOLD));p.setTextAlign(Paint.Align.CENTER);p.setColor(-928513);p.setShadowLayer(f,0,.015f*n,-10608256);
            p.setTextSize(.21f*n);canvas.drawText("MONARCA",x,y+.01f*n,p);p.setTextSize(.19f*n);canvas.drawText("coin",x,y+.23f*n,p);p.clearShadowLayer();
        }
    }
}
