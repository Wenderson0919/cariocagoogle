package com.nexion.launcher.update;

import android.content.Context;
import android.content.pm.PackageInfo;
import android.os.Build;
import android.util.Log;
import com.nexion.online.R;
import com.google.gson.Gson;
import java.net.URL;
import javax.net.ssl.HttpsURLConnection;
import java.io.*;
import java.nio.charset.StandardCharsets;

public class LauncherUpdateChecker {
    private static final String TAG = "CariocaUpdater";
    public interface UpdateCheckListener {void onUpdateAvailable(UpdateInfo info);void onNoUpdateAvailable();void onError(String error);}

    public static void checkForUpdate(Context context, UpdateCheckListener listener) {
        Context app = context.getApplicationContext();
        new Thread(() -> {
            UpdateInfo info = null;
            long installed;
            String endpoint;
            try {
                endpoint = app.getString(R.string.carioca_update_url).trim();
                if (endpoint.isEmpty()) throw new IOException("Endereço de atualização não configurado");
                PackageInfo current = app.getPackageManager().getPackageInfo(app.getPackageName(), 0);
                installed = Build.VERSION.SDK_INT >= 28 ? current.getLongVersionCode() : current.versionCode;
            } catch (Exception e) {
                Log.w(TAG, "Configuração do atualizador", e);
                listener.onError("Configuração de atualização inválida");
                return;
            }
            String detail = "Servidor indisponível";
            for (int attempt = 1; attempt <= 3; attempt++) {
                try {
                    info = readManifest(endpoint, attempt);
                    if (info.getVersionCode() <= 0) throw new IOException("Código de versão inválido");
                    if (info.isUpdate() && info.getVersionCode() > installed) {
                        if (info.getVersion() == null || info.getVersion().trim().isEmpty() ||
                            info.getSha256() == null || !info.getSha256().matches("(?i)[0-9a-f]{64}") ||
                            info.getUpdateUrl() == null || !"https".equalsIgnoreCase(new URL(info.getUpdateUrl()).getProtocol()))
                            throw new IOException("Manifesto de atualização inválido");
                    }
                    Log.i(TAG, "Instalada=" + installed + ", remota=" + info.getVersionCode() + ", ativa=" + info.isUpdate());
                    break;
                } catch (Exception e) {
                    info = null;
                    detail = e instanceof IOException && e.getMessage() != null && e.getMessage().startsWith("HTTP ") ? e.getMessage() : e.getClass().getSimpleName();
                    Log.w(TAG, "Tentativa " + attempt + "/3", e);
                    if (attempt < 3) {
                        try { Thread.sleep(600L * attempt); }
                        catch (InterruptedException interrupted) { Thread.currentThread().interrupt(); break; }
                    }
                }
            }
            if (info == null) { listener.onError("Não foi possível verificar a atualização (" + detail + ")"); return; }
            if (info.isUpdate() && info.getVersionCode() > installed) listener.onUpdateAvailable(info);
            else listener.onNoUpdateAvailable();
        }, "CariocaUpdateCheck").start();
    }

    private static UpdateInfo readManifest(String endpoint, int attempt) throws Exception {
        URL url = new URL(endpoint + (endpoint.contains("?") ? "&" : "?") + "_carioca=" + System.currentTimeMillis() + "-" + attempt);
        if (!"https".equalsIgnoreCase(url.getProtocol())) throw new IOException("HTTPS obrigatório");
        HttpsURLConnection c = (HttpsURLConnection) url.openConnection();
        try {
            c.setConnectTimeout(8000);
            c.setReadTimeout(8000);
            c.setInstanceFollowRedirects(false);
            c.setUseCaches(false);
            c.setRequestProperty("Cache-Control", "no-cache, no-store, max-age=0");
            c.setRequestProperty("Pragma", "no-cache");
            c.setRequestProperty("Accept", "application/json, text/plain");
            int status = c.getResponseCode();
            if (status != 200) throw new IOException("HTTP " + status);
            ByteArrayOutputStream buffer = new ByteArrayOutputStream();
            try (InputStream in = c.getInputStream()) {
                byte[] b = new byte[4096]; int n;
                while ((n = in.read(b)) != -1) {
                    if (buffer.size() + n > 65536) throw new IOException("Manifesto muito grande");
                    buffer.write(b, 0, n);
                }
            }
            UpdateInfo info = new Gson().fromJson(new String(buffer.toByteArray(), StandardCharsets.UTF_8), UpdateInfo.class);
            if (info == null) throw new IOException("Manifesto inválido");
            return info;
        } finally { c.disconnect(); }
    }
}
