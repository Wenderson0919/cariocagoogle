package imperio.hud;

import org.json.JSONException;
import org.json.JSONObject;

/** Conversão pura do protocolo contextual. Não desenha nem envia comandos. */
public final class InteracaoHud {
    public static final class Acao {
        public final boolean visivel;
        public final String legenda, comando, icone;
        Acao(boolean visivel, String legenda, String comando, String icone) {
            this.visivel=visivel;this.legenda=legenda;this.comando=comando;this.icone=icone;
        }
    }
    private static final Acao FECHADA = new Acao(false,"","","");
    private InteracaoHud() {}
    // '1|entrar|Local', '1|sair|Local', '1|obra|Local', ou '0'.
    // Local é deliberadamente ignorado: a legenda original não o exibe.
    public static Acao deAcao(String corpo) {
        if ("0".equals(corpo)) return FECHADA;
        if (corpo == null) return null;
        String[] partes=corpo.split("\\|",3);
        if(partes.length!=3 || !"1".equals(partes[0])) return null;
        switch(partes[1]) {
            case "entrar": return new Acao(true,"ENTRAR","/entrar","porta");
            case "sair": return new Acao(true,"SAIR","/sair","porta");
            case "obra": return new Acao(true,"INTERAGIR","/obraacao","porta");
            default: return null;
        }
    }
    // Retorna null se não é uma atualização contextual válida. Não executa ia.
    public static Acao deHud(JSONObject pacote) throws JSONException {
        if (pacote==null || !pacote.has("it")) return null;
        Object it=pacote.get("it"); if(!(it instanceof String)) throw new JSONException("it invalido");
        String legenda=(String)it;
        if(legenda.isEmpty()) return FECHADA;
        if(!pacote.has("ia")) return null;
        Object ia=pacote.get("ia"); if(!(ia instanceof String)) throw new JSONException("ia invalido");
        String cmd=(String)ia;
        if(!cmd.equals("/interagir") && !cmd.equals("/obraacao") && !cmd.equals("/mercadoace") && !cmd.equals("/entrar") && !cmd.equals("/sair")) return null;
        if ((cmd.equals("/interagir") || cmd.equals("/obraacao")) && !legenda.equals("INTERAGIR")) return null;
        if (cmd.equals("/mercadoace")) {
            if (!legenda.equals("INTERACTUAR") && !legenda.equals("INTERAGIR")) return null;
            legenda="INTERAGIR";
        }
        if (cmd.equals("/entrar") && !legenda.equals("ENTRAR")) return null;
        if (cmd.equals("/sair") && !legenda.equals("SAIR")) return null;
        String icone=pacote.optString("ii", "porta");
        if(!icone.equals("porta")) return null;
        if(cmd.equals("/interagir") && legenda.equals("INTERAGIR")) legenda="IC_ACOES";
        return new Acao(true,legenda,cmd,icone);
    }
}
