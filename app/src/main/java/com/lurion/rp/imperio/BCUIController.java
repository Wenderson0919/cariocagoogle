package com.nexion.online.imperio;

import android.annotation.SuppressLint;
import android.app.Activity;
import android.graphics.Color;
import android.os.Handler;
import android.os.Looper;
import android.view.View;
import android.view.ViewGroup;
import android.webkit.JavascriptInterface;
import android.webkit.WebResourceRequest;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import org.json.JSONObject;
import java.nio.charset.Charset;

/** Primeira integração experimental da UI Império. NÃO é o cliente Black City. */
public final class BCUIController {
    public interface Responder { void enviar(int dialogId, int botao, int lista, byte[] texto); }
    private final Activity activity;
    private final Responder responder;
    private Runnable onAbrirConfig;
    public void setOnAbrirConfig(Runnable r) { this.onAbrirConfig = r; }
    private final Handler main = new Handler(Looper.getMainLooper());
    private WebView view;
    private boolean pronta, esperando;
    private int dialogId = -1, sequencia;
    private BCUIProtocolo.Pedido pendente;
    private Runnable prazo;
    private static final Charset ENCODING = java.nio.charset.StandardCharsets.UTF_8;

    public BCUIController(Activity activity, Responder responder) {
        this.activity = activity; this.responder = responder;
    }
    public boolean aceita(String titulo, String conteudo) {
        BCUIProtocolo.Pedido p = BCUIProtocolo.parse(titulo, conteudo);
        if (p == null) return false;
        try { new JSONObject(p.dados); return true; }
        catch (Exception invalido) { return false; }
    }
    @SuppressLint({"SetJavaScriptEnabled", "AddJavascriptInterface"})
    private void criar() {
        if (view != null) return;
        view = new WebView(activity);
        view.setBackgroundColor(Color.TRANSPARENT);
        view.setVisibility(View.GONE);
        view.setVerticalScrollBarEnabled(false);
        view.setHorizontalScrollBarEnabled(false);
        WebSettings s = view.getSettings();
        s.setJavaScriptEnabled(true);
        s.setDomStorageEnabled(true);
        s.setAllowFileAccess(true);
        s.setAllowContentAccess(false);
        s.setAllowFileAccessFromFileURLs(false);
        s.setAllowUniversalAccessFromFileURLs(false);
        s.setBlockNetworkLoads(true);
        s.setCacheMode(WebSettings.LOAD_NO_CACHE);
        view.addJavascriptInterface(new Ponte(), "BCBridge");
        view.setWebViewClient(new WebViewClient() {
            @Override public boolean shouldOverrideUrlLoading(WebView v, String url) { return true; }
            @Override public boolean shouldOverrideUrlLoading(WebView v, WebResourceRequest request) { return true; }
            @Override public void onPageFinished(WebView v, String url) {
                if (view != v || !"file:///android_asset/bcui/index.html".equals(url)) return;
                pronta = true;
                renderizar();
            }
        });
        activity.addContentView(view, new ViewGroup.LayoutParams(-1, -1));
        view.loadUrl("file:///android_asset/bcui/index.html");
    }
    public void mostrar(int id, String titulo, String conteudo) {
        if (!aceita(titulo, conteudo)) return;
        BCUIProtocolo.Pedido p = BCUIProtocolo.parse(titulo, conteudo);
        cancelarPrazo();
        esperando = false; sequencia++; dialogId = id; pendente = p;
        if ("fechar".equals(p.tela)) { fecharLocal(); return; }
        criar();
        view.onResume();
        view.setVisibility(View.VISIBLE);
        view.bringToFront();
        renderizar();
    }
    private void renderizar() {
        if (!pronta || view == null || pendente == null || dialogId < 0) return;
        final int versao = sequencia;
        final BCUIProtocolo.Pedido p = pendente;
        pendente = null;
        String js = "(function(){try{if(typeof window.bcAbrir!=='function')return 'sem_bcAbrir';"
                + "return window.bcAbrir(" + JSONObject.quote(p.tela) + ",JSON.parse("
                + JSONObject.quote(p.dados) + "))?'ok':'sem_tela';}catch(e){return 'sem_tela';}})()";
        view.evaluateJavascript(js, result -> {
            if (versao != sequencia || dialogId < 0) return;
            if (!"\"ok\"".equals(result)) {
                String reason = "\"sem_bcAbrir\"".equals(result) ? "sem_bcAbrir|" : "sem_tela|";
                responder.enviar(dialogId, 1, -1, reason.getBytes(ENCODING));
                fecharLocal();
            }
        });
    }
    private final class Ponte {
        @JavascriptInterface public void enviar(String acao, String valor) {
            final String resposta = BCUIProtocolo.resposta(acao, valor);
            if (resposta == null) return;
            main.post(() -> {
                if (dialogId < 0 || esperando || view == null || view.getVisibility() != View.VISIBLE) return;
                final int atual = dialogId, versao = sequencia;
                esperando = true;
                responder.enviar(atual, 1, -1, resposta.getBytes(ENCODING));
                cancelarPrazo();
                prazo = () -> { if (sequencia == versao && esperando) fecharLocal(); };
                main.postDelayed(prazo, 5000L);
            });
        }
        @JavascriptInterface public void fechar() {
            main.post(() -> {
                if (dialogId >= 0 && !esperando) responder.enviar(dialogId, 1, -1, "fechar|".getBytes(ENCODING));
                fecharLocal();
            });
        }
        @JavascriptInterface public void abrirConfigGraficos() {
            main.post(() -> {
                if (dialogId >= 0 && !esperando) responder.enviar(dialogId, 1, -1, "fechar|".getBytes(ENCODING));
                fecharLocal();
                if (onAbrirConfig != null) onAbrirConfig.run();
            });
        }
    }
    public void fecharLocal() {
        sequencia++; cancelarPrazo(); dialogId = -1; esperando = false; pendente = null;
        if (view != null) {
            view.setVisibility(View.GONE);
            if (pronta) view.evaluateJavascript("window.bcFechar&&window.bcFechar()", null);
            view.onPause();
        }
    }
    public void pausar() {
        if (view != null) view.onPause();
    }
    public void retomar() {
        if (view != null && view.getVisibility() == View.VISIBLE) view.onResume();
    }
    public void limparCache() {
        if (view != null) {
            try { view.clearCache(false); } catch (Exception ignored) {}
        }
    }
    private void cancelarPrazo() { if (prazo != null) { main.removeCallbacks(prazo); prazo = null; } }
    public void destruir() {
        fecharLocal();
        if (view != null) {
            view.removeJavascriptInterface("BCBridge");
            if (view.getParent() instanceof ViewGroup) ((ViewGroup)view.getParent()).removeView(view);
            view.destroy(); view = null; pronta = false;
        }
    }
}
