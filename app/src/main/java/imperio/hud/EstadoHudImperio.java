package imperio.hud;

import java.util.ArrayList;
import java.util.Collections;
import java.util.Iterator;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Set;
import org.json.JSONException;
import org.json.JSONObject;

/** Núcleo de estado independente da interface e do JNI. NÃO conectado ao APK.
 * Pacotes podem atualizar apenas parte dos campos. Campos desconhecidos são
 * devolvidos ao chamador, que deve encaminhá-los ao subsistema correspondente.
 */
public final class EstadoHudImperio {
    private static final String ALFABETO = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz-_";
    private static final int MAX_ICONES = 1200;
    public static final class Icone {
        public final int tipo;
        public final float x, y;
        Icone(int t, float x, float y) { tipo=t; this.x=x; this.y=y; }
    }
    public static final class Estado {
        public final Integer hp, colete, fome, sede, dinheiro, nivel, xp, xpMax, id, arma, municao, procurado, visivel;
        public final String nick;
        // Quando v=0 e vo!=0, o cliente histórico oculta também o radar.
        // Em v=0 sem vo, o HUD some mas o radar continua visível.
        public final boolean radarOculto;
        public final List<Icone> icones;
        public final long revisaoIcones;
        Estado(EstadoHudImperio s) {
            hp=s.hp; colete=s.colete; fome=s.fome; sede=s.sede; dinheiro=s.dinheiro;
            nivel=s.nivel; xp=s.xp; xpMax=s.xpMax; id=s.id; arma=s.arma;
            municao=s.municao; procurado=s.procurado; nick=s.nick; visivel=s.visivel;
            radarOculto=s.radarOculto;
            icones=Collections.unmodifiableList(new ArrayList<>(s.icones)); revisaoIcones=s.revisaoIcones;
        }
    }
    public static final class Resultado {
        public final Estado estado;
        public final Set<String> naoTratados;
        Resultado(Estado e, Set<String> n) { estado=e; naoTratados=Collections.unmodifiableSet(n); }
        // Ser conhecido aqui não significa que já foi exibido ou entregue a outro módulo.
        // Não usar este resultado sozinho para ocultar mensagens do chat.
    }
    private Integer hp,colete,fome,sede,dinheiro,nivel,xp,xpMax,id,arma,municao,procurado,visivel;
    private String nick;
    private boolean radarOculto;
    private List<Icone> icones = new ArrayList<>();
    private long revisaoIcones;

    public synchronized Estado estado() { return new Estado(this); }

    public synchronized Resultado receber(String json) throws JSONException {
        if (json == null || json.length() > 8192) throw new JSONException("tamanho invalido");
        JSONObject o = new JSONObject(json);
        // Valida todo o pacote ANTES de alterar o estado. Os pacotes SA-MP podem
        // conter campos adicionais que devem seguir para os devidos consumidores.
        Integer nhp=numero(o,"hp",hp), nar=numero(o,"ar",colete), nfo=numero(o,"fo",fome),
                nse=numero(o,"se",sede), nd=numero(o,"d",dinheiro), nnv=numero(o,"nv",nivel),
                nxp=numero(o,"xp",xp), nxm=numero(o,"xm",xpMax), nid=numero(o,"id",id),
                nwid=numero(o,"wid",arma), npr=numero(o,"pr",procurado),
                nvis=numero(o,"v",visivel);
        // O original lê vo apenas junto de v e usa zero quando ele falta.
        Integer vo=o.has("v") ? numero(o,"vo",0) : 0;
        boolean nRadarOculto=o.has("v") ? nvis==0 && vo!=0 : radarOculto;
        // ArmasHUD do 3.37 só processa munição quando "wid" está presente.
        // Se veio arma sem "wam", não reutilizar a munição da arma anterior.
        Integer nwam=o.has("wid") ? numero(o,"wam",null) : municao;
        String nnick=texto(o,"nk",nick);
        List<Icone> ni = o.has("mtc") ? new ArrayList<>() : new ArrayList<>(icones);
        if (o.has("mt")) {
            String bloco=texto(o,"mt",null);
            if (bloco.length()%5 != 0 || bloco.length()/5 > MAX_ICONES-ni.size())
                throw new JSONException("bloco de icones invalido");
            for (int i=0; i<bloco.length(); i+=5) {
                int[] v=new int[5];
                for (int j=0;j<5;j++) {
                    v[j]=ALFABETO.indexOf(bloco.charAt(i+j));
                    if(v[j]<0) throw new JSONException("caractere de icone invalido");
                }
                ni.add(new Icone(v[0], (v[1]*64+v[2])*6000f/4095f-3000f,
                        (v[3]*64+v[4])*6000f/4095f-3000f));
            }
        }
        Set<String> desconhecidos=new LinkedHashSet<>();
        Iterator<String> keys=o.keys();
        while(keys.hasNext()) {
            String k=keys.next();
            switch(k) {
                case "hp": case "ar": case "fo": case "se": case "d": case "nv":
                case "xp": case "xm": case "id": case "wid": case "wam": case "pr":
                case "nk": case "mtc": case "mt": case "v": case "vo": break;
                default: desconhecidos.add(k);
            }
        }
        hp=nhp;colete=nar;fome=nfo;sede=nse;dinheiro=nd;nivel=nnv;xp=nxp;xpMax=nxm;
        id=nid;arma=nwid;municao=nwam;procurado=npr;nick=nnick;icones=ni;visivel=nvis;radarOculto=nRadarOculto;
        if (o.has("mtc") || o.has("mt")) revisaoIcones++;
        return new Resultado(new Estado(this),desconhecidos);
    }
    private static Integer numero(JSONObject o,String k,Integer anterior) throws JSONException {
        if(!o.has(k)) return anterior;
        Object value=o.get(k);
        if(!(value instanceof Number)) throw new JSONException("campo nao numerico: "+k);
        Number n=(Number)value;
        double v=n.doubleValue();
        if(!Double.isFinite(v) || v != Math.rint(v) || v < Integer.MIN_VALUE || v > Integer.MAX_VALUE)
            throw new JSONException("inteiro invalido: "+k);
        return n.intValue();
    }
    private static String texto(JSONObject o,String k,String anterior) throws JSONException {
        if(!o.has(k)) return anterior;
        Object v=o.get(k);
        if(!(v instanceof String)) throw new JSONException("texto invalido: "+k);
        return (String)v;
    }
}
