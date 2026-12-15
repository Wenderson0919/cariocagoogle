package imperio.hud;

import android.app.Activity;
import android.os.Handler;
import android.os.Looper;
import android.widget.FrameLayout;
import java.util.concurrent.atomic.AtomicBoolean;

/** Controlador candidato. Só é conectado ao ciclo do jogo pelo script separado
 * ativar_hud_candidato.py, exclusivamente em cópia de desenvolvimento.
 * Diálogos, radar, arma e demais funções ainda não estão concluídos nem testados
 * no aparelho. Não filtra mensagens do chat e não constitui versão de entrega.
 */
public final class HudCoordenador {
    public interface Tela {
        void interacaoMudou(InteracaoHud.Acao acao);
    }
    private final Activity activity;
    private final FrameLayout parent;
    private final HudIngress ingress;
    private final HudImperioView.Acoes acoes;
    private final Tela tela;
    private final BotaoInteracao.Enviar enviarInteracao;
    private final BolhasChat.Alternar alternarChat;
    private final VelocimetroImperioView.Ponte ponteVeiculo;
    private VelocimetroImperioView velocimetro;
    private BolhasChat bolhas;
    private BotaoInteracao botao;
    private final Handler principal = new Handler(Looper.getMainLooper());
    private final AtomicBoolean atualizacaoAgendada = new AtomicBoolean();
    private HudImperioView hud;
    private boolean visivel, encerrado;
    private long revisaoIconesEnviada = -1;
    private Boolean radarVisivelEnviado;
    private void atualizarRadar(EstadoHudImperio.Estado atual) {
        boolean visivel = !atual.radarOculto;
        if ((radarVisivelEnviado == null || radarVisivelEnviado != visivel) && acoes.radarVisivel(visivel))
            radarVisivelEnviado = visivel;
    }
    private void enviarIconesSeMudaram(EstadoHudImperio.Estado atual) {
        if (atual.revisaoIcones != revisaoIconesEnviada && acoes.iconesAtualizados(atual.icones))
            revisaoIconesEnviada = atual.revisaoIcones;
    }
    public HudCoordenador(Activity activity, FrameLayout parent, HudIngress ingress,
                          HudImperioView.Acoes acoes, Tela tela, BotaoInteracao.Enviar enviarInteracao, BolhasChat.Alternar alternarChat, VelocimetroImperioView.Ponte ponteVeiculo) {
        if(activity==null||parent==null||ingress==null||acoes==null||tela==null||enviarInteracao==null) throw new IllegalArgumentException();
        this.activity=activity;this.parent=parent;this.ingress=ingress;this.acoes=acoes;this.tela=tela;
        this.enviarInteracao=enviarInteracao;this.alternarChat=alternarChat;
        if(alternarChat==null || ponteVeiculo==null)throw new IllegalArgumentException();
        this.ponteVeiculo=ponteVeiculo;
    }
    // Pode ser chamado na thread nativa que recebe mensagens. O parser não
    // altera o chat: reconhecer o pacote não prova processamento completo.
    public boolean receber(byte[] payload, boolean acao) {
        boolean ok=acao ? ingress.receberAcao(payload) : ingress.receber(payload);
        if(ok) agendar();
        return ok;
    }
    private void agendar() {
        if(!atualizacaoAgendada.compareAndSet(false,true)) return;
        principal.post(() -> {
            atualizacaoAgendada.set(false);
            if(encerrado || activity.isFinishing() || activity.isDestroyed()) return;
            EstadoHudImperio.Estado atual=ingress.snapshot();
            enviarIconesSeMudaram(atual);
            atualizarRadar(atual);
            boolean exibir=visivel && (atual.visivel==null || atual.visivel!=0);
            if(hud != null) { hud.mostrar(exibir); hud.atualizar(atual); }
            InteracaoHud.Acao estado=ingress.interacao();
            if(botao != null) botao.atualizar(estado,exibir);
            if(bolhas != null) bolhas.mostrar(exibir);
            if(velocimetro != null) velocimetro.mostrar(exibir);
            tela.interacaoMudou(estado);
        });
    }
    // Chamar somente na thread principal. Não chamar antes do spawn real.
    public void mostrar(boolean mostrar) {
        if(encerrado) return;
        visivel=mostrar;
        if(mostrar && hud==null) hud=new HudImperioView(activity,parent,acoes);
        if(mostrar && botao==null) botao=new BotaoInteracao(activity,parent,enviarInteracao);
        if(mostrar && bolhas==null) bolhas=new BolhasChat(activity,parent,alternarChat,() -> enviarInteracao.executar(10));
        if(mostrar && velocimetro==null) velocimetro=new VelocimetroImperioView(activity,parent,ponteVeiculo,ingress);
        EstadoHudImperio.Estado atual=ingress.snapshot();
        enviarIconesSeMudaram(atual);
        atualizarRadar(atual);
        boolean exibir=mostrar && (atual.visivel==null || atual.visivel!=0);
        if(hud!=null) { hud.mostrar(exibir); if(exibir) hud.atualizar(atual); }
        if(botao!=null) botao.atualizar(ingress.interacao(),exibir);
        if(bolhas!=null) bolhas.mostrar(exibir);
        if(velocimetro!=null) velocimetro.mostrar(exibir);
    }
    public boolean visivel() { return visivel && !encerrado; }
    public void destruir() {
        encerrado=true;visivel=false;
        if(velocimetro!=null) { velocimetro.remover();velocimetro=null; }
        if(bolhas!=null) { bolhas.remover();bolhas=null; }
        if(botao!=null) { botao.remover();botao=null; }
        if(hud!=null) { hud.remover();hud=null; }
    }
}
