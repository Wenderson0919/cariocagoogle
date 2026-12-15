package imperio.hud;

/** Observa apenas o saldo confirmado pelo servidor; nao altera a carteira. */
final class DinheiroDelta {
    private Integer anterior;
    private String jogador;

    long atualizar(Integer saldo, String nick) {
        if (nick != null && !nick.equals(jogador)) {
            if (jogador != null) anterior = null;
            jogador = nick;
        }
        if (saldo == null) return 0L;
        long delta = anterior == null ? 0L : (long) saldo - anterior;
        anterior = saldo;
        return delta;
    }
    void limpar() { anterior = null; jogador = null; }
}
