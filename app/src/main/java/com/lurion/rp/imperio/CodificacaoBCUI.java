package com.nexion.online.imperio;

import java.nio.ByteBuffer;
import java.nio.charset.CharacterCodingException;
import java.nio.charset.Charset;
import java.nio.charset.CodingErrorAction;
import java.nio.charset.StandardCharsets;

/** Codificação experimental do protocolo BCUI para GM em UTF-8. */
public final class CodificacaoBCUI {
    private static final Charset LEGADO=Charset.forName("windows-1252");
    private CodificacaoBCUI() {}
    public static String decodificar(byte[] dados) {
        if(dados==null)return "";
        try {
            return StandardCharsets.UTF_8.newDecoder().onMalformedInput(CodingErrorAction.REPORT)
                    .onUnmappableCharacter(CodingErrorAction.REPORT).decode(ByteBuffer.wrap(dados)).toString();
        } catch(CharacterCodingException e) { return new String(dados,LEGADO); }
    }
    // Nunca parte um caractere no meio de uma sequência UTF-8. Rejeita surrogate
    // inválido e caracteres de controle que rompem o protocolo de resposta.
    public static String resposta(String acao,String valor,int maxBytes) {
        if(acao==null || !acao.matches("[a-zA-Z0-9_]{1,23}") || maxBytes<acao.length()+1)return null;
        if(valor==null)valor="";
        for(int i=0;i<valor.length();i++) {
            char c=valor.charAt(i);
            if(c==0 || c=='\n' || c=='\r')return null;
            if(Character.isHighSurrogate(c)) {
                if(i+1>=valor.length() || !Character.isLowSurrogate(valor.charAt(i+1)))return null;
                i++;
            } else if(Character.isLowSurrogate(c))return null;
        }
        StringBuilder saida=new StringBuilder(acao).append('|');
        int tamanho=acao.length()+1;
        for(int i=0;i<valor.length();) {
            int cp=valor.codePointAt(i), bytes=cp<=0x7f?1:cp<=0x7ff?2:cp<=0xffff?3:4;
            if(tamanho+bytes>maxBytes)break;
            saida.appendCodePoint(cp);tamanho+=bytes;i+=Character.charCount(cp);
        }
        return saida.toString();
    }
}
