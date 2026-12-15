package imperio.hud;

import org.json.JSONObject;

/** Hodômetro recebido da GM. Nunca usa distância simulada pelo cliente. */
public final class QuilometragemVeiculo {
    private int id=-1, km=-1;
    private long recebido=-1;

    public synchronized void receber(JSONObject dados, long agora) {
        if (dados==null || !dados.has("ickm") || !dados.has("icve")) return;
        Object a=dados.opt("ickm"), b=dados.opt("icve");
        // Evita conversão de valores parciais, decimais ou strings arbitrárias.
        if (!(a instanceof Integer || a instanceof Long) || !(b instanceof Integer || b instanceof Long)) {
            limpar(); return;
        }
        long k=((Number)a).longValue(), v=((Number)b).longValue();
        if (k<0 || k>Integer.MAX_VALUE || v<=0 || v>=65535 || agora<0) { limpar(); return; }
        km=(int)k; id=(int)v; recebido=agora;
    }
    public synchronized int ler(int veiculo, long agora) {
        long idade=agora-recebido;
        if (veiculo!=id || km<0 || recebido<0 || idade<0 || idade>=4000) return -1;
        return Math.min(km,99999);
    }
    public synchronized void limpar() { id=-1; km=-1; recebido=-1; }
}
