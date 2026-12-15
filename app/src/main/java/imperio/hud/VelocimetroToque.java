package imperio.hud;
/** Geometria de toque do velocímetro 3.37. Não executa comandos. */
public final class VelocimetroToque {
    private VelocimetroToque() {}
    public static int botao(float x,float y,float largura,float altura,boolean ativo,boolean motorista) {
        if(!ativo || !motorista || !Float.isFinite(x) || !Float.isFinite(y) ||
           !Float.isFinite(largura) || !Float.isFinite(altura) || largura<=0 || altura<=0) return -1;
        float px=x*250f/largura, py=y*90f/altura;
        if(py<27f || py>63f) return -1;
        if(px>=49f && px<82f) return 0; // farol
        if(px>168f && px<=201f) return 1; // motor
        return -1;
    }
}
