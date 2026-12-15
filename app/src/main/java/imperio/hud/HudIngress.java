package imperio.hud;

import java.nio.ByteBuffer;
import java.nio.charset.CharacterCodingException;
import java.nio.charset.CodingErrorAction;
import java.nio.charset.Charset;
import java.nio.charset.StandardCharsets;
import org.json.JSONException;
import org.json.JSONObject;

/** Etapa experimental, sem controle do chat nem UI. Payload sem envelope §HUD§. */
public final class HudIngress {
    private final EstadoHudImperio estado = new EstadoHudImperio();
    private final QuilometragemVeiculo kmVeiculo = new QuilometragemVeiculo();
    private int aceitos, invalidos;
    private InteracaoHud.Acao interacao;
    private static final Charset LATIN = Charset.forName("windows-1252");

    public synchronized boolean receber(byte[] pacote) {
        if (pacote == null || pacote.length == 0 || pacote.length > 255) { invalidos++; return false; }
        try {
            String texto = decodificar(pacote);
            // Parse primeiro: alterações inválidas não devem modificar o estado.
            JSONObject json = new JSONObject(texto);
            InteracaoHud.Acao acao = InteracaoHud.deHud(json);
            estado.receber(texto);
            kmVeiculo.receber(json,android.os.SystemClock.uptimeMillis());
            if (acao != null) interacao = acao;
            aceitos++;
            return true;
        } catch (JSONException e) {
            invalidos++;
            return false;
        }
    }
    public synchronized boolean receberAcao(byte[] pacote) {
        if (pacote == null || pacote.length == 0 || pacote.length > 255) { invalidos++; return false; }
        InteracaoHud.Acao acao = InteracaoHud.deAcao(decodificar(pacote));
        if (acao == null) { invalidos++; return false; }
        interacao = acao; aceitos++; return true;
    }
    private static String decodificar(byte[] pacote) {
        try {
            return StandardCharsets.UTF_8.newDecoder()
                    .onMalformedInput(CodingErrorAction.REPORT)
                    .onUnmappableCharacter(CodingErrorAction.REPORT)
                    .decode(ByteBuffer.wrap(pacote)).toString();
        } catch (CharacterCodingException e) {
            return new String(pacote, LATIN);
        }
    }
    public synchronized InteracaoHud.Acao interacao() { return interacao; }
    public synchronized EstadoHudImperio.Estado snapshot() { return estado.estado(); }
    public int quilometragem(int id, long agora) { return kmVeiculo.ler(id,agora); }
    public void limparQuilometragem() { kmVeiculo.limpar(); }
    public synchronized int aceitos() { return aceitos; }
    public synchronized int invalidos() { return invalidos; }
}
