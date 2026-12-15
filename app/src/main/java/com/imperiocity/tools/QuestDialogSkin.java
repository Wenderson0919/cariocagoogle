package com.imperiocity.tools;

import android.content.res.ColorStateList;
import android.graphics.Color;
import android.text.SpannableString;
import android.text.style.ForegroundColorSpan;
import android.util.Log;
import android.util.TypedValue;
import android.view.View;
import android.view.ViewGroup;
import android.widget.TextView;
import java.lang.ref.WeakReference;
import java.lang.reflect.Field;
import java.lang.reflect.Method;

/** Ajuste APENAS do diálogo 9793 já enviado pelo servidor. Sem alterar respostas ou dados. */
public final class QuestDialogSkin {
  private static WeakReference<Object> currentAdapter = new WeakReference<Object>(null);
  private static WeakReference<Object> savedManager = new WeakReference<Object>(null);
  private static float[] savedSizes; private static ColorStateList[] savedColors;
  private static int screenH, firstColumn;
  private QuestDialogSkin() {}
  private static Field field(Object o,String name) throws Exception { Field f=o.getClass().getDeclaredField(name);f.setAccessible(true);return f; }
  private static Object get(Object o,String name) throws Exception {return field(o,name).get(o);}
  private static void integer(Object o,String name,int value) throws Exception {field(o,name).setInt(o,value);}
  private static void bool(Object o,String name,boolean value) throws Exception {field(o,name).setBoolean(o,value);}
  private static View find(View root,String name) {
    int id=root.getResources().getIdentifier(name,"id",root.getContext().getPackageName());return id==0?null:root.findViewById(id);
  }
  public static void reset(Object manager) {
    try {
      currentAdapter=new WeakReference<Object>(null);
      if(savedManager.get()==manager && savedSizes!=null) {
        TextView[] hdr=(TextView[])get(manager,"mDialogTabField");
        for(int i=0;i<hdr.length && i<savedSizes.length;i++) if(hdr[i]!=null){hdr[i].setTextSize(TypedValue.COMPLEX_UNIT_PX,savedSizes[i]);hdr[i].setTextColor(savedColors[i]);}
      }
      savedManager=new WeakReference<Object>(null);savedSizes=null;savedColors=null;
    }catch(Throwable t){Log.w("ICQuestSkin","restaurar",t);}
  }
  public static void apply(Object manager) {
    try {
      if(field(manager,"mCurrentDialogId").getInt(manager)!=9793 || field(manager,"mDialogStyle").getInt(manager)!=5) return;
      View root=(View)get(manager,"mMainLayout"), body=(View)get(manager,"mDialogBody"), list=(View)get(manager,"mDialogListLayout");
      Object adapter=get(manager,"mListAdapter");TextView[] hdr=(TextView[])get(manager,"mDialogTabField");
      if(root==null||body==null||list==null||adapter==null||hdr==null||hdr.length<2)return;
      int w=root.getRootView().getWidth(),h=root.getRootView().getHeight();
      if(w<=0||h<=0){w=root.getResources().getDisplayMetrics().widthPixels;h=root.getResources().getDisplayMetrics().heightPixels;}
      if(w<=0||h<=0)return;if(h>w){int t=w;w=h;h=t;}
      screenH=h;firstColumn=Math.round(w*.22f);currentAdapter=new WeakReference<Object>(adapter);
      savedManager=new WeakReference<Object>(manager);savedSizes=new float[hdr.length];savedColors=new ColorStateList[hdr.length];
      for(int i=0;i<hdr.length;i++) if(hdr[i]!=null){savedSizes[i]=hdr[i].getTextSize();savedColors[i]=hdr[i].getTextColors();}
      // A lista pode crescer para mostrar mais linhas, mas nunca inventa progresso.
      ViewGroup.LayoutParams lp=list.getLayoutParams();lp.height=Math.round(h*.56f);list.setLayoutParams(lp);
      int[] sizes=(int[])get(adapter,"mTabSizes");sizes[0]=firstColumn;sizes[1]=Math.round(w*.15f);
      integer(adapter,"mFieldsCount",2);bool(adapter,"mbSkip",true);
      hdr[0].setText("Missão");hdr[1].setText("Status");
      for(int i=0;i<2;i++){hdr[i].setTextSize(TypedValue.COMPLEX_UNIT_PX,h*.023f);hdr[i].setTextColor(Color.WHITE);}
      View captionView=find(root,"dialog_caption");
      if(captionView instanceof TextView){TextView caption=(TextView)captionView;String s=caption.getText().toString().replace("Missoes","Missões");SpannableString ss=new SpannableString(s);int p=s.indexOf('(');if(p>=0)ss.setSpan(new ForegroundColorSpan(0xff93989c),p,s.length(),0);caption.setText(ss);}
      View next=find(root,"button_positive_text");if(next instanceof TextView && "Proximo".contentEquals(((TextView)next).getText()))((TextView)next).setText("Próximo");
    }catch(Throwable t){Log.w("ICQuestSkin","aplicar",t);}
  }
  public static void row(Object adapter,Object holder) {
    if(adapter!=currentAdapter.get())return;
    try {
      TextView[] cells=(TextView[])get(holder,"mFields");if(cells==null||cells.length<2)return;
      Method mv=holder.getClass().getMethod("getMView");View row=(View)mv.invoke(holder);
      int rh=Math.max(1,Math.round(screenH*.075f));ViewGroup.LayoutParams rp=row.getLayoutParams();
      if(rp!=null&&rp.height!=rh){rp.height=rh;row.setLayoutParams(rp);}
      for(int i=0;i<2;i++){
        TextView t=cells[i];if(t==null)continue;t.setTextSize(TypedValue.COMPLEX_UNIT_PX,screenH*.021f);
        int pad=Math.max(0,(rh-t.getLineHeight())/2);t.setPadding(t.getPaddingLeft(),pad,t.getPaddingRight(),pad);
        if(i==0){ViewGroup.LayoutParams p=t.getLayoutParams();if(p!=null&&p.width!=firstColumn){p.width=firstColumn;t.setLayoutParams(p);}t.setTextColor(Color.WHITE);}
        else t.setTextColor(t.getText().toString().equalsIgnoreCase("Concluido")?0xff37b177:0xff9aa8aa);
        String value=t.getText().toString();value=value.replace("Cartao Bancario","Cartão Bancário").replace("Nao concluido","Não concluído").replace("Concluido","Concluído").replace("Indisponivel","Indisponível").replace("Publico","Público");
        if(!value.contentEquals(t.getText()))t.setText(value);
      }
    }catch(Throwable t){Log.w("ICQuestSkin","linha",t);}
  }
}
