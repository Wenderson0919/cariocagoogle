package com.nexion.launcher.activity;

import android.app.Dialog;
import android.content.Context;
import android.content.ClipboardManager;
import android.content.ClipData;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Handler;
import android.os.Looper;
import android.view.View;
import android.view.Gravity;
import android.widget.*;
import com.nexion.online.R;
import java.net.*;
import java.util.*;
import java.util.concurrent.*;
import org.json.*;

/** Only queries configured project servers. No account details sent with status packets. */
final class CariocaServers {
    static final class Server {
        final String name, host; final int port, color;
        int online=-1, max=0; boolean checked=false;
        Server(String n,String h,int p,int c){name=n;host=h;port=p;color=c;}
        boolean configured(){return !host.isEmpty() && port>0 && port<=65535;}
        String status(){return !configured()?"Indisponível":!checked?"Verificando...":online<0?"Em Manutenção":online+"/"+max+" Online";}
    }
    private final MainActivity a;
    private final TextView uid, summary;
    private final Handler handler=new Handler(Looper.getMainLooper());
    private final ExecutorService worker=Executors.newSingleThreadExecutor();
    private final ArrayList<Server> servers=new ArrayList<>();
    private Server selected;
    private Dialog dialog;
    private LinearLayout cards;
    private boolean active, visible, closed, busy;
    private final Runnable refresh=new Runnable(){public void run(){if(!active||!visible||closed)return; poll(); handler.postDelayed(this,20000);}};
    CariocaServers(MainActivity activity, String defaultHost, int defaultPort){
        a=activity; uid=a.findViewById(R.id.carioca_uid); summary=a.findViewById(R.id.carioca_server_summary);
        int[] colors={0xff2d5275,0xff24583d,0xff725b24,0xff684632,0xff69343b,0xff565965};
        try(java.io.InputStream in=a.getAssets().open("carioca_servers.json")){
            java.io.ByteArrayOutputStream out=new java.io.ByteArrayOutputStream(); byte[] buf=new byte[1024]; int n; while((n=in.read(buf))!=-1)out.write(buf,0,n);
            JSONArray entries=new JSONArray(out.toString("UTF-8"));
            for(int i=0;i<Math.min(6,entries.length());i++) {JSONObject o=entries.getJSONObject(i); servers.add(new Server(o.getString("name"),o.optString("host", ""),o.optInt("port",0),colors[i]));}
        }catch(Exception ignored){servers.clear();}
        if(servers.isEmpty()||!servers.get(0).configured()) {servers.clear(); servers.add(new Server("Carioca Brasil 🇧🇷 #01",defaultHost,defaultPort,colors[0]));}
        selected=servers.get(0);
        String saved=a.getPreferences(Context.MODE_PRIVATE).getString("carioca_server","");
        for(Server s:servers) if(s.configured()&&(s.host+":"+s.port).equals(saved))selected=s;
        applySelection();
        summary.setOnClickListener(v->show());
        uid.setOnClickListener(v->{String id=a.cariocaUid();if(id.isEmpty())return; ClipboardManager cm=(ClipboardManager)a.getSystemService(Context.CLIPBOARD_SERVICE); if(cm!=null){cm.setPrimaryClip(ClipData.newPlainText("UID Carioca",id));Toast.makeText(a,"UID copiado",Toast.LENGTH_SHORT).show();}});
        render();
    }
    private void applySelection(){a.setSelectedServer(selected.host,Integer.toString(selected.port));}
    void setVisible(boolean v){visible=v;uid.setVisibility(v?View.VISIBLE:View.GONE);summary.setVisibility(v?View.VISIBLE:View.GONE);if(!v&&dialog!=null)dialog.dismiss();render();schedule();}
    void setActive(boolean v){active=v;if(v)applySelection();schedule();}
    private void schedule(){handler.removeCallbacks(refresh);if(active&&visible&&!closed)handler.post(refresh);}
    void close(){closed=true;handler.removeCallbacks(refresh);if(dialog!=null)dialog.dismiss();worker.shutdownNow();}
    private void poll(){if(busy||closed)return;busy=true;worker.execute(()->{
        int[][] result=new int[servers.size()][];for(int i=0;i<servers.size();i++)if(servers.get(i).configured())result[i]=query(servers.get(i));
        handler.post(()->{busy=false;if(closed||a.isDestroyed())return;for(int i=0;i<servers.size();i++){Server s=servers.get(i);if(!s.configured())continue;s.checked=true;s.online=result[i]==null?-1:result[i][0];s.max=result[i]==null?0:result[i][1];}render();});
    });}
    // SAMP query i: 11-byte header, password flag, uint16 players, uint16 capacity (little endian).
    static int[] query(Server s){try{
        InetAddress address=InetAddress.getByName(s.host); byte[] ip=address.getAddress();if(ip.length!=4)return null;
        byte[] q={'S','A','M','P',ip[0],ip[1],ip[2],ip[3],(byte)s.port,(byte)(s.port>>8),'i'};
        for(int attempt=0;attempt<2;attempt++)try(DatagramSocket sock=new DatagramSocket()){
            sock.connect(address,s.port);sock.setSoTimeout(1600);sock.send(new DatagramPacket(q,q.length));byte[] b=new byte[4096];DatagramPacket reply=new DatagramPacket(b,b.length);sock.receive(reply);
            if(reply.getLength()<16)continue;boolean same=true;for(int i=0;i<11;i++)if(b[i]!=q[i])same=false;if(!same)continue;
            int count=(b[12]&255)|((b[13]&255)<<8), cap=(b[14]&255)|((b[15]&255)<<8);if(cap>0&&count<=cap)return new int[]{count,cap};
        }catch(java.io.IOException ignored){}
    }catch(Exception ignored){}return null;}
    private int dp(float v){return (int)(v*a.getResources().getDisplayMetrics().density+.5f);}
    private GradientDrawable bg(int color,int stroke){GradientDrawable d=new GradientDrawable();d.setColor(color);d.setCornerRadius(dp(9));if(stroke!=0)d.setStroke(dp(1),stroke);return d;}
    private TextView label(String value,int size,int color){TextView t=new TextView(a);t.setText(value);t.setTextSize(size);t.setTextColor(color);t.setGravity(Gravity.CENTER_VERTICAL);return t;}
    private void render(){String id=a.cariocaUid();uid.setText(id.isEmpty()?"UID indisponível":"UID: "+id+"  ▣");uid.setEnabled(!id.isEmpty());uid.setContentDescription("Copiar UID da conta");
        android.text.SpannableString value=new android.text.SpannableString(selected.name+"  ▾\n"+selected.status());int start=value.toString().indexOf('\n')+1;
        value.setSpan(new android.text.style.ForegroundColorSpan(selected.online>=0?0xff91da39:0xffffd54f),start,value.length(),0);summary.setText(value);
        if(dialog!=null&&dialog.isShowing()&&cards!=null)renderCards();}
    private void show(){if(closed||!visible||a.isFinishing())return;if(dialog!=null&&dialog.isShowing())return;
        dialog=CariocaFullscreen.dialog(a,android.R.style.Theme_Material_NoActionBar_Fullscreen);
        LinearLayout root=new LinearLayout(a);root.setOrientation(LinearLayout.VERTICAL);root.setPadding(dp(18),dp(12),dp(18),dp(12));root.setBackground(new GradientDrawable(GradientDrawable.Orientation.TL_BR,new int[]{0xff252348,0xff161b27,0xff161b27}));
        LinearLayout header=new LinearLayout(a);header.setGravity(Gravity.CENTER_VERTICAL);TextView back=label("‹   ESCOLHA O SERVIDOR",18,Color.WHITE);back.setPadding(dp(8),0,0,0);header.addView(back,new LinearLayout.LayoutParams(0,dp(48),1));back.setOnClickListener(v->dialog.dismiss());
        TextView all=label("TODOS OS SERVIDORES  ↻",12,Color.WHITE);all.setPadding(dp(14),0,dp(14),0);all.setBackground(bg(0xff26352a,0xff76944a));header.addView(all,new LinearLayout.LayoutParams(-2,dp(38)));all.setOnClickListener(v->poll());root.addView(header);
        ScrollView scroll=new ScrollView(a);cards=new LinearLayout(a);cards.setOrientation(LinearLayout.VERTICAL);scroll.addView(cards);root.addView(scroll,new LinearLayout.LayoutParams(-1,0,1));dialog.setContentView(root);dialog.setOnDismissListener(d->{dialog=null;cards=null;});dialog.show();renderCards();poll();}
    private void renderCards(){cards.removeAllViews();int columns=a.getResources().getConfiguration().screenWidthDp>=680?4:2;
        for(int i=0;i<servers.size();i+=columns){LinearLayout row=new LinearLayout(a);row.setOrientation(LinearLayout.HORIZONTAL);cards.addView(row,new LinearLayout.LayoutParams(-1,-2));
            for(int j=0;j<columns;j++){LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(0,dp(102),1);lp.setMargins(dp(5),dp(5),dp(5),dp(5));if(i+j>=servers.size()){row.addView(new View(a),lp);continue;}Server s=servers.get(i+j);LinearLayout card=new LinearLayout(a);card.setOrientation(LinearLayout.VERTICAL);card.setPadding(dp(12),dp(9),dp(12),dp(9));card.setBackground(bg(s.color,s==selected?0xffeeeeee:0));
                TextView title=label((s.online>=0?"●  ":"○  ")+s.name,13,Color.WHITE);title.setTypeface(null,Typeface.BOLD);card.addView(title,new LinearLayout.LayoutParams(-1,0,1));TextView stat=label(s.status(),12,s.online>=0?0xffb9f35a:0xffffd54f);card.addView(stat,new LinearLayout.LayoutParams(-1,dp(22)));
                if(s.online>=0){ProgressBar progress=new ProgressBar(a,null,android.R.attr.progressBarStyleHorizontal);progress.setMax(s.max);progress.setProgress(s.online);progress.setProgressTintList(android.content.res.ColorStateList.valueOf(0xff9be238));card.addView(progress,new LinearLayout.LayoutParams(-1,dp(10)));}
                row.addView(card,lp);card.setEnabled(s.configured()&&s.online>=0);card.setOnClickListener(v->{selected=s;a.getPreferences(Context.MODE_PRIVATE).edit().putString("carioca_server",s.host+":"+s.port).apply();applySelection();if(dialog!=null)dialog.dismiss();render();});}
        }}
}
