package com.nexion.online;

import android.os.Bundle;
import android.util.Log;
import android.content.Intent;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.SurfaceView;
import android.view.View;

import android.view.ViewGroup;
import android.widget.FrameLayout;


import com.google.firebase.crashlytics.FirebaseCrashlytics;
import com.nexion.online.ui.CustomKeyboard;
import com.nexion.online.ui.LoadingScreen;
import com.nexion.online.ui.dialog.DialogManager;


// @Obfuscate // This line is commented out to prevent method renaming/removal
public class SAMP extends GTASA implements CustomKeyboard.InputListener, HeightProvider.HeightListener {
    private static final String TAG = "SAMP";
    private static SAMP instance;
    private static final int CARIOCA_MIC_REQUEST = 17321;
    private final android.os.Handler cbMicHandler = new android.os.Handler(android.os.Looper.getMainLooper());
    private boolean cbMicForeground, cbMicAsking;
    private native void nativeCariocaMicPermission(boolean granted);
    private native boolean nativeCariocaTakeMicRequest();
    private boolean cbHasMicPermission() {
        return android.os.Build.VERSION.SDK_INT < 23 || checkSelfPermission(android.Manifest.permission.RECORD_AUDIO)
            == android.content.pm.PackageManager.PERMISSION_GRANTED;
    }
    private boolean cbMicLastReported = false;
    private boolean cbMicReportedOnce = false;
    private final Runnable cbMicPoll = new Runnable() {
        @Override public void run() {
            if (!cbMicForeground || isFinishing() || isDestroyed()) return;
            boolean hasPerm = cbHasMicPermission();
            if (!cbMicReportedOnce || hasPerm != cbMicLastReported) {
                nativeCariocaMicPermission(hasPerm);
                cbMicLastReported = hasPerm;
                cbMicReportedOnce = true;
            }
            if (!hasPerm && nativeCariocaTakeMicRequest() && !cbMicAsking) {
                cbMicAsking = true;
                requestPermissions(new String[]{android.Manifest.permission.RECORD_AUDIO}, CARIOCA_MIC_REQUEST);
            }
            if (cbMicForeground) cbMicHandler.postDelayed(this, hasPerm ? 1500 : 350);
        }
    };

    private DialogManager mDialog;
    private int cariocaAuthSequence;
    private volatile imperio.hud.HudCoordenador mImperioHud;
    // Somente observação experimental: ainda não controla chat, radar nem UI.
    private final imperio.hud.HudIngress mImperioHudIngress = new imperio.hud.HudIngress();
    // Interface interna ainda não invocada: 0 menu, 1 entrar, 2 sair,
    // 3 interagir, 4 obra. Troca de arma não implementada.
    private native boolean nativeEnfileirarAcaoImperio(int id);
    private native void nativeEstadoSistemaImperio(boolean ativo);
    private volatile long mImperioRadarSessao;
    private native void nativeRadarImperio(long sessao,int x,int y,int raio,int largura,int altura);
    private native long nativeAssetsImperio(android.content.res.AssetManager assets,long sessao);
    private native boolean nativeIconesImperio(long sessao,float[] pontos);
    private native boolean nativeChatImperio(long sessao,boolean oculto);
    private native boolean nativeVisibilidadeRadarImperio(long sessao,boolean visivel);
    private native float[] nativeLerVeiculoImperio();
    private boolean observeImperioHud(byte[] payload, boolean acao) {
        imperio.hud.HudCoordenador c = mImperioHud;
        if (c != null && !isFinishing() && !isDestroyed()) return c.receber(payload, acao);
        // Sem consumidor visual, observar o estado não autoriza ocultar chat.
        if (acao) mImperioHudIngress.receberAcao(payload);
        else mImperioHudIngress.receber(payload);
        return false;
    }
    private com.nexion.online.imperio.BCUIController mImperioBCUI;

    private CustomKeyboard mKeyboard;
    private HeightProvider mHeightProvider;

    private LoadingScreen mLoadingScreen;
    private boolean mMusicStarted = false;




    public static SAMP getInstance() {
        return instance;
    }

    private void showTab()
    {

    }

    private void hideTab()
    {

    }

    private void setTab(int id, String name, int score, int ping)
    {

    }

    private void clearTab()
    {

    }

    /**
     * Este método é chamado pelo código nativo (C++) para exibir a tela de carregamento.
     * Nós o executamos na thread principal da UI para que as animações funcionem corretamente.
     */
    private void showLoadingScreen()
    {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (mLoadingScreen != null) {
                    mLoadingScreen.show();
                }
            }
        });
    }

    /**
     * Pula direto para "Autenticando..." quando o C++ termina a inicialização.
     */
    private void skipToAuthenticating()
    {
        if (mLoadingScreen != null) {
            mLoadingScreen.skipToAuthenticating();
        }
    }

    /**
     * Chamado quando o C++ termina de carregar os recursos do jogo.
     */
    private void onGameReady()
    {
        if (mLoadingScreen != null) {
            mLoadingScreen.onGameReady();
        }
    }

    /**
     * Chamado quando o C++ inicia a conexão de rede.
     */
    private void onNetworkReady()
    {
        if (mLoadingScreen != null) {
            mLoadingScreen.onNetworkReady();
        }
    }

    /**
     * Este método é chamado pelo código nativo (C++) para ocultar a tela de carregamento.
     */
    private void hideLoadingScreen()
    {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (mLoadingScreen != null) {
                    mLoadingScreen.stopMusic();
                    mLoadingScreen.hide();
                }
            }
        });
    }

    /**
     * Atualiza o texto de status do carregamento. Chamado pelo código nativo (C++).
     */
    private void updateLoadingStatus(final String status)
    {
        if (mLoadingScreen != null) {
            mLoadingScreen.updateStatus(status);
        }
    }

    /**
     * Inicia a sequência automática de status de carregamento.
     */
    private void startLoadingSequence()
    {
        if (mLoadingScreen != null) {
            mLoadingScreen.startLoadingSequence();
        }
    }

    /**
     * Configura a playlist de música e começa a tocar. Chamado pelo código nativo (C++).
     */
    private void setMusicPlaylist(final String[] tracks, final String title)
    {
        if (mLoadingScreen != null) {
            mLoadingScreen.setPlaylist(tracks, title);
        }
    }

    /**
     * Para a música da tela de carregamento. Chamado pelo código nativo (C++).
     */
    private void stopLoadingMusic()
    {
        if (mLoadingScreen != null) {
            mLoadingScreen.stopMusic();
        }
    }

    public void setPauseState(boolean pause) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (pause) {
                    mDialog.hideWithoutReset();
                }
                else {
                    if(mDialog.isShow)
                        mDialog.showWithOldContent();
                }
            }
        });
    }



    public void exitGame(){
        // Teste isolado não inicializa Firebase da source de terceiros.

        finishAndRemoveTask();
        System.exit(0);
    }

    /**
     * Chamado pelo código nativo (C++) quando o jogador toca em
     * "CLIQUE AQUI PARA REINICIAR" na tela de conexão perdida.
     * Volta para a tela inicial do launcher.
     */
    public void goToLauncher(){
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                try {
                    // Esconde a superficie do jogo e deixa a janela preta ANTES de
                    // abrir a launcher: impede que o ultimo frame do GTA (ainda
                    // renderizando) apareca atras da tela inicial.
                    try {
                        android.view.SurfaceView surfaceView = GetSurfaceView();
                        if (surfaceView != null) {
                            surfaceView.setVisibility(android.view.View.GONE);
                        }
                        getWindow().setBackgroundDrawable(new android.graphics.drawable.ColorDrawable(android.graphics.Color.BLACK));
                    } catch (Exception ignored) {
                    }

                    // Traz a MainActivity (tela inicial do launcher) para o topo.
                    Intent launcherIntent = new Intent(SAMP.this, com.nexion.launcher.activity.MainActivity.class);
                    launcherIntent.addFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP | Intent.FLAG_ACTIVITY_SINGLE_TOP | Intent.FLAG_ACTIVITY_NEW_TASK);
                    startActivity(launcherIntent);

                    // Mata o processo IMEDIATAMENTE, antes que o onDestroy rode o
                    // cleanup nativo do GTASA (systemCleanup -> cleanup() destrói o
                    // mutex da fila de eventos EGL enquanto a thread NVEvent ainda
                    // espera eventos -> pthread_mutex_lock on destroyed mutex ->
                    // SIGABRT). O exitGame() original nunca crashava justamente
                    // porque faz System.exit(0) antes do cleanup. O Android
                    // restaura a MainActivity (launcher) quando o processo voltar.
                    finishAndRemoveTask();
                    System.exit(0);
                } catch (Exception e) {
                    Log.e(TAG, "Erro ao voltar para o launcher: " + e.getMessage());
                }
            }
        });
    }

    private void setImperioHudVisible(boolean visivel) {
        runOnUiThread(() -> { if (mImperioHud != null && !isFinishing() && !isDestroyed()) mImperioHud.mostrar(visivel); });
    }

    public void showDialog(int dialogId, int dialogTypeId, byte[] bArr, byte[] bArr2, byte[] bArr3, byte[] bArr4) {
        final String caption = new String(bArr, java.nio.charset.StandardCharsets.UTF_8);
        final boolean bcui = "BCUI".equals(caption);
        final String content = bcui ? com.nexion.online.imperio.CodificacaoBCUI.decodificar(bArr2)
                : new String(bArr2, java.nio.charset.StandardCharsets.UTF_8);
        final String leftBtnText = bcui ? com.nexion.online.imperio.CodificacaoBCUI.decodificar(bArr3)
                : new String(bArr3, java.nio.charset.StandardCharsets.UTF_8);
        final String rightBtnText = bcui ? com.nexion.online.imperio.CodificacaoBCUI.decodificar(bArr4)
                : new String(bArr4, java.nio.charset.StandardCharsets.UTF_8);
        runOnUiThread(() -> {
            if (dialogId == 29701 && "CARIOCA_AUTH".equals(caption)) {
                final int sequence = ++cariocaAuthSequence;
                if (mDialog == null || isFinishing() || isDestroyed()) return;
                if (mDialog.isShow) mDialog.Hide();
                if (mImperioBCUI != null) mImperioBCUI.fecharLocal();
                CariocaGameAuth.claim(this, content.trim(), proof -> {
                    if (sequence != cariocaAuthSequence || isFinishing() || isDestroyed() || mDialog == null) return;
                    if (proof == null) android.widget.Toast.makeText(this,"Falha ao validar Google. Volte ao launcher.",android.widget.Toast.LENGTH_LONG).show();
                    mDialog.sendDialogResponse(proof == null ? 0 : 1, dialogId, 0,
                        (proof == null ? "" : proof).getBytes(java.nio.charset.StandardCharsets.UTF_8));
                });
                return;
            }
            if (mImperioBCUI != null && mImperioBCUI.aceita(caption, content)) {
                if (mDialog.isShow) mDialog.Hide();
                mImperioBCUI.mostrar(dialogId, caption, content);
            } else {
                if (mImperioBCUI != null) mImperioBCUI.fecharLocal();
                mDialog.show(dialogId, dialogTypeId, caption, content, leftBtnText, rightBtnText);
            }
        });
    }

    public void showEditObject()
    {
        Log.d("SAMP_JNI_FIX", "showEditObject() called from native code. Doing nothing.");
    }

    public void hideEditObject()
    {
        Log.d("SAMP_JNI_FIX", "hideEditObject() called from native code. Doing nothing.");
    }

    // Native functions that need empty counterparts in Java
    private native void onInputEnd(byte[] str);

    // Empty methods to satisfy native calls
    private void showKeyboard()
    {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                Log.d("AXL", "showKeyboard()");
                mKeyboard.ShowInputLayout();
            }
        });
    }

    private void hideKeyboard()
    {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                mKeyboard.HideInputLayout();
            }
        });
    }

    public void OnInputEnd(String str) {
        // This function is potentially called by a UI element, which then calls the native onInputEnd
        byte[] toReturn = str.getBytes();

        try {
            onInputEnd(toReturn);
        }
        catch (UnsatisfiedLinkError e5) {
            Log.e(TAG, e5.getMessage());
        }
    }


    @Override
    public void onCreate(Bundle savedInstanceState) {

        Log.i(TAG, "**** onCreate");
        super.onCreate(savedInstanceState);

        //if(!SignatureChecker.isSignatureValid(this, getPackageName()))
        //{
        //Toast.makeText(this, "Use original launcher! No remake", Toast.LENGTH_LONG).show();
        //return;
        //}

        //mHeightProvider = new HeightProvider(this);

        mImperioRadarSessao = nativeAssetsImperio(getAssets(),0);
        mDialog = new DialogManager(this);
        FrameLayout camadaHud = findViewById(com.nexion.online.R.id.ui_layout);
        if (camadaHud != null) {
            mImperioHud = new imperio.hud.HudCoordenador(this, camadaHud, mImperioHudIngress,
                new imperio.hud.HudImperioView.Acoes() {
                    @Override public void abrirMenu() { nativeEnfileirarAcaoImperio(0); }
                    @Override public void trocarArma() { nativeEnfileirarAcaoImperio(5); }
                    @Override public void radarPosicionado(int x,int y,int r,int w,int h) { nativeRadarImperio(mImperioRadarSessao,x,y,r,w,h); }
                    @Override public boolean radarVisivel(boolean visivel) { return nativeVisibilidadeRadarImperio(mImperioRadarSessao,visivel); }
                    @Override public String formatarMunicao(int arma,int total) { return imperio.hud.MunicaoHud.formatar(arma,total); }
                    @Override public boolean iconesAtualizados(java.util.List<imperio.hud.EstadoHudImperio.Icone> icones) {
                        float[] dados = new float[icones.size()*3];
                        int i=0; for (imperio.hud.EstadoHudImperio.Icone p : icones) { dados[i++]=p.tipo; dados[i++]=p.x; dados[i++]=p.y; }
                        return nativeIconesImperio(mImperioRadarSessao,dados);
                    }
                }, acao -> {}, acao -> nativeEnfileirarAcaoImperio(acao), oculto -> nativeChatImperio(mImperioRadarSessao,oculto),
                new imperio.hud.VelocimetroImperioView.Ponte() {
                    @Override public float[] ler() { return nativeLerVeiculoImperio(); }
                    @Override public boolean enviar(int acao) { return nativeEnfileirarAcaoImperio(acao); }
                });
        }
        mImperioBCUI = new com.nexion.online.imperio.BCUIController(this,
            (id, botao, lista, texto) -> mDialog.sendDialogResponse(botao, id, lista, texto));
        mImperioBCUI.setOnAbrirConfig(() -> nativeEnfileirarAcaoImperio(8));

        mKeyboard = new CustomKeyboard(this);

        mLoadingScreen = new LoadingScreen(this);

        // --- A solução final está aqui ---
        // Assim que a activity é criada, exibimos a tela de carregamento.
        // Não esperamos mais pela chamada vinda do C++.
        showLoadingScreen();

        // Inicia a música de fundo automaticamente
        // A playlist será configurada pelo C++ quando os recursos estiverem prontos
        // Por enquanto, apenas atualizamos o status inicial
        if (mLoadingScreen != null) {
            mLoadingScreen.updateStatus(LoadingScreen.STATUS_RESOURCES);
        }

        instance = this;

        try {
            // O processo Android pode manter a engine nativa viva entre duas
            // Activities. Solicita a limpeza da sessão RakNet anterior antes
            // de permitir uma nova conexão.
            nativeRequestSessionReset();
            initializeSAMP();
        } catch (UnsatisfiedLinkError e5) {
            Log.e(TAG, e5.getMessage());
        }



    }

    private native void initializeSAMP();

    private native void nativeRequestSessionReset();



    @Override
    public void onStart() {
        Log.i(TAG, "**** onStart");
        super.onStart();
    }

    @Override
    public void onRestart() {
        Log.i(TAG, "**** onRestart");
        super.onRestart();
    }

    @Override
    public void onResume() {
        Log.i(TAG, "**** onResume");
        super.onResume();
        nativeEstadoSistemaImperio(true);
        cbMicForeground=true;
        cbMicReportedOnce=false;
        if (mImperioBCUI != null) mImperioBCUI.retomar();
        cbMicHandler.removeCallbacks(cbMicPoll);
        cbMicHandler.post(cbMicPoll);
        //mHeightProvider.init(view);
    }

    @Override
    public void onPostResume() {
        super.onPostResume();
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
    }

    @Override
    public void onRequestPermissionsResult(
            int requestCode, String[] permissions, int[] grantResults) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults);
        if (requestCode==CARIOCA_MIC_REQUEST) {
            cbMicAsking=false;
            boolean granted=cbHasMicPermission();
            nativeCariocaMicPermission(granted && cbMicForeground);
            android.widget.Toast.makeText(this, granted ? "Microfone autorizado. Segure para falar." :
                "Microfone não autorizado. Permita em Configurações do Android se desejar usar o VOIP.", android.widget.Toast.LENGTH_LONG).show();
        }
    }

    @Override
    public void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
    }

    @Override
    public void onUserLeaveHint() {
        super.onUserLeaveHint();
    }

    @Override
    public void onTrimMemory(int level) {
        super.onTrimMemory(level);
        if (level >= TRIM_MEMORY_RUNNING_LOW && mImperioBCUI != null) {
            mImperioBCUI.limparCache();
        }
    }

    public native void onEventBackPressed();

    @Override
    public void onBackPressed() {
        super.onBackPressed();
        onEventBackPressed();
    }

    @Override
    public boolean onKeyDown(int keyCode, KeyEvent event) {
        if(keyCode == KeyEvent.KEYCODE_BACK)
        {
            onEventBackPressed();
        }
        return super.onKeyDown(keyCode, event);
    }

    @Override
    public void onPause() {
        Log.i(TAG, "**** onPause");
        cbMicForeground=false;
        cbMicHandler.removeCallbacks(cbMicPoll);
        if (mImperioBCUI != null) mImperioBCUI.pausar();
        nativeCariocaMicPermission(false);
        nativeEstadoSistemaImperio(false);
        super.onPause();
    }

    @Override
    public void onStop() {
        Log.i(TAG, "**** onStop");
        super.onStop();
    }

    @Override
    public void onDestroy() {
        Log.i(TAG, "**** onDestroy");
        try {
            nativeRequestSessionReset();
        } catch (UnsatisfiedLinkError ignored) {
            // A biblioteca pode já ter sido descarregada durante o encerramento.
        }
        nativeAssetsImperio(null,mImperioRadarSessao);
        mImperioRadarSessao = 0;
        if (mImperioHud != null) { mImperioHud.destruir(); mImperioHud = null; }
        if (mImperioBCUI != null) mImperioBCUI.destruir();
        if (mLoadingScreen != null) {
            mLoadingScreen.releaseMusic();
        }
        super.onDestroy();
    }

    @Override
    public void onHeightChanged(int orientation, int height) {
        //mDialog.onHeightChanged(height);
        if (mKeyboard != null) {
            mKeyboard.onHeightChanged(height);
        }
    }

    public void setKeyboardOffset(int offset) {
        nativeSetKeyboardOffset(offset);
    }

    private native void nativeSetKeyboardOffset(int offset);

    public void updateKeyboardInput(String text) {
        nativeUpdateKeyboardInput(text);
    }

    private native void nativeUpdateKeyboardInput(String text);



}
