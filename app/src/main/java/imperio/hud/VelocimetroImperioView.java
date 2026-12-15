package imperio.hud;

import android.app.Activity;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.PorterDuff;
import android.graphics.PorterDuffColorFilter;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.os.SystemClock;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import java.io.InputStream;
import java.util.HashMap;
import java.util.Locale;

/** Candidato baseado no velocímetro do Império 3.37; NÃO é release.
 * Status copiado pela thread do jogo; ações encaminhadas por fila fechada.
 * Sem combustível/odômetro falsos. Precisa de validação Android/servidor.
 */
public final class VelocimetroImperioView extends View implements Runnable {
    public interface Ponte { float[] ler(); boolean enviar(int acao); }
    private final Ponte ponte;
    private final HudIngress ingress;
    private final Paint paint=new Paint(Paint.ANTI_ALIAS_FLAG|Paint.FILTER_BITMAP_FLAG);
    private final HashMap<String,Bitmap> imagens=new HashMap<>();
    private Typeface fonte=Typeface.DEFAULT_BOLD;
    private boolean ligado, ativo, motorista, fixado;
    private float velocidade, saude;
    private int motor=-1,farol=-1, pressionado=-1, idVeiculo=-1, km=-1;
    private long ultimoToque;
    private static final String[] RECURSOS={"speedometer_off","speedometer_scale","speedometr_fuel_icon", "speedometr_hp_icon","speedometr_light_off","speedometr_engine_off_icon"};
    public VelocimetroImperioView(Activity a, FrameLayout parent, Ponte ponte, HudIngress ingress) {
        super(a);if(a==null || parent==null || ponte==null || ingress==null)throw new IllegalArgumentException();
        this.ponte=ponte;this.ingress=ingress;
        for(String nome:RECURSOS) try(InputStream in=a.getAssets().open("imperio_velocimetro/"+nome+".png")) { Bitmap b=BitmapFactory.decodeStream(in); if(b!=null)imagens.put(nome,b); } catch(Exception ignorado){}
        try { fonte=Typeface.createFromAsset(a.getAssets(),"imperio_velocimetro/visby_round_cf_extra_bold.ttf"); } catch(Exception ignorado){}
        float d=getResources().getDisplayMetrics().density;
        FrameLayout.LayoutParams lp=new FrameLayout.LayoutParams(Math.round(350*d),Math.round(126*d),Gravity.BOTTOM|Gravity.CENTER_HORIZONTAL);
        lp.bottomMargin=Math.round(8*d);
        setVisibility(View.INVISIBLE);setFocusable(false);setClickable(true);
        parent.addView(this,lp);
    }
    public void mostrar(boolean exibir) {
        if(ligado==exibir)return;
        ligado=exibir;
        if(!exibir){ingress.limparQuilometragem();ativo=false;pressionado=-1;setVisibility(View.INVISIBLE);removeCallbacks(this);}
        else if(fixado){removeCallbacks(this);post(this);}
    }
    @Override protected void onAttachedToWindow(){super.onAttachedToWindow();fixado=true;if(ligado)post(this);}
    @Override protected void onDetachedFromWindow(){fixado=false;ligado=false;removeCallbacks(this);super.onDetachedFromWindow();}
    public void remover(){ligado=false;removeCallbacks(this);if(getParent() instanceof ViewGroup)((ViewGroup)getParent()).removeView(this);}
    @Override public void run(){
        if(!ligado || !fixado)return;
        float[] d=ponte.ler();
        boolean valido=d!=null && d.length>=7 && d[0]==1 && Float.isFinite(d[6]) && d[6]>0 && d[6]<65535 && Float.isFinite(d[2]) && Float.isFinite(d[3]);
        ativo=valido;motorista=valido && d[1]==1;
        if(valido){velocidade=Math.max(0,Math.min(999,d[2]));saude=Math.max(0,Math.min(100,d[3]/10f));motor=(int)d[4];farol=(int)d[5];idVeiculo=(int)d[6];km=ingress.quilometragem(idVeiculo,SystemClock.uptimeMillis());}
        else { if(ativo || idVeiculo!=-1)ingress.limparQuilometragem(); idVeiculo=-1;km=-1;pressionado=-1; }
        int vis=ativo?View.VISIBLE:View.INVISIBLE;if(getVisibility()!=vis)setVisibility(vis);
        invalidate();postDelayed(this,ativo?100:400);
    }
    private void img(Canvas c,String name,float x,float y,float w,float h,int estado){
        Bitmap b=imagens.get(name);if(b==null)return;
        paint.setStyle(Paint.Style.FILL);paint.setColor(Color.WHITE);paint.setAlpha(estado==0?160:255);
        paint.setColorFilter(estado==1?new PorterDuffColorFilter(0xff39e179,PorterDuff.Mode.SRC_IN):null);
        c.drawBitmap(b,null,new RectF(x,y,x+w,y+h),paint);paint.setColorFilter(null);paint.setAlpha(255);
    }
    private void text(Canvas c,String s,float x,float y,float size,int color){
        paint.setColorFilter(null);paint.setColor(color);paint.setAlpha(255);paint.setStyle(Paint.Style.FILL);
        paint.setTypeface(fonte);paint.setTextAlign(Paint.Align.CENTER);paint.setTextSize(size);c.drawText(s,x,y,paint);
    }
    @Override protected void onDraw(Canvas c){
        super.onDraw(c);if(!ativo || getWidth()<=0 || getHeight()<=0)return;
        c.save();c.scale(getWidth()/250f,getHeight()/90f);
        img(c,"speedometr_light_off",50,30,32,30,farol);
        img(c,"speedometr_engine_off_icon",168,30,32,30,motor);
        img(c,"speedometer_off",82,3,86,86,-1);
        paint.setColorFilter(null);paint.setStyle(Paint.Style.STROKE);paint.setStrokeWidth(4);paint.setStrokeCap(Paint.Cap.BUTT);paint.setColor(0xfffec705);
        c.drawArc(new RectF(87,8,163,84),180,Math.min(1,velocidade/370f)*180,false,paint);paint.setStyle(Paint.Style.FILL);
        img(c,"speedometer_scale",82,3,86,43,-1);
        text(c,String.format(Locale.US,"%d",(int)velocidade),125,52,24,Color.WHITE);
        text(c,"km/h",125,61,8,0xffaaaaaa);
        img(c,"speedometr_fuel_icon",94,53,8,10,-1);text(c,"--",98,51,7,Color.WHITE);
        img(c,"speedometr_hp_icon",150,54,11,9,-1);text(c,String.format(Locale.US,"%d%%",(int)saude),155,51,7,Color.WHITE);
        text(c,km<0?"------":String.format(Locale.US,"S%05d",km),125,72,7,Color.WHITE);c.restore();
    }
    @Override public boolean onTouchEvent(MotionEvent e){
        int tipo=e.getActionMasked();int alvo=VelocimetroToque.botao(e.getX(),e.getY(),getWidth(),getHeight(),ativo,motorista);
        if(tipo==MotionEvent.ACTION_DOWN){pressionado=alvo;return alvo>=0;}
        if(tipo==MotionEvent.ACTION_CANCEL){boolean havia=pressionado>=0;pressionado=-1;return havia;}
        if(tipo==MotionEvent.ACTION_UP){int a=pressionado;pressionado=-1;if(a<0)return false;
            long now=SystemClock.uptimeMillis();if(alvo==a && now-ultimoToque>=450){ultimoToque=now;ponte.enviar(a==0?7:6);performClick();}return true;}
        return pressionado>=0;
    }
    @Override public boolean performClick(){super.performClick();return true;}
}
