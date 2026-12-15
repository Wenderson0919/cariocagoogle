package com.nexion.online.imperio;

/** Protocolo de diálogo BCUI. Esta classe não depende de Android. */
public final class BCUIProtocolo {
    public static final int MAX_CONTEUDO = 8192;
    public static final int MAX_RESPOSTA = 180;
    private BCUIProtocolo() {}

    public static final class Pedido {
        public final String tela, dados;
        Pedido(String tela, String dados) { this.tela = tela; this.dados = dados; }
    }
    public static Pedido parse(String titulo, String conteudo) {
        if (!"BCUI".equals(titulo) || conteudo == null || conteudo.length() > MAX_CONTEUDO) return null;
        int i = conteudo.indexOf('|');
        if (i < 1 || i > 32) return null;
        String tela = conteudo.substring(0, i);
        if (!tela.matches("[a-z0-9_]+")) return null;
        String dados = conteudo.substring(i + 1).trim();
        if (dados.length() < 2 || dados.charAt(0) != '{' || dados.charAt(dados.length() - 1) != '}') return null;
        return new Pedido(tela, dados);
    }
    public static String resposta(String acao, String valor) {
        return CodificacaoBCUI.resposta(acao, valor, MAX_RESPOSTA);
    }
}
