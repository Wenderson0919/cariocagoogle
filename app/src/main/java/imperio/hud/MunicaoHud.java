package imperio.hud;

/** Formatação equivalente ao fallback de AmmoBridge do Império 3.37.
 * A leitura nativa do carregador ainda não foi ligada; sem snapshot confiável,
 * mostrar o total enviado pela GM, sem inventar divisão de munição.
 */
public final class MunicaoHud {
    private MunicaoHud() {}
    public static String formatar(int arma, int total) { return Integer.toString(total); }
    public static String formatarComSnapshot(int arma,int total,boolean valido,int armaSnapshot,int carregador,int totalSnapshot) {
        if(valido && arma==armaSnapshot && carregador>=0 && totalSnapshot>=carregador)
            return carregador+"/"+(totalSnapshot-carregador);
        return formatar(arma,total);
    }
}
