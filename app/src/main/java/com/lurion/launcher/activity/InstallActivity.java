package com.nexion.launcher.activity;

import android.Manifest;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.os.Handler;
import android.os.Looper;
import android.view.WindowManager;
import android.widget.TextView;
import android.widget.Toast;

import androidx.core.app.ActivityCompat;
import androidx.core.app.NotificationCompat;
import androidx.core.app.NotificationManagerCompat;
import androidx.appcompat.app.AppCompatActivity;

import com.akexorcist.roundcornerprogressbar.RoundCornerProgressBar;
import com.nexion.online.R;
import com.nexion.launcher.api.Api;
import com.nexion.launcher.util.Util;

import com.liulishuo.filedownloader.BaseDownloadTask;
import com.liulishuo.filedownloader.FileDownloadSampleListener;
import com.liulishuo.filedownloader.FileDownloader;

import java.io.BufferedInputStream;
import java.io.BufferedOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.ArrayList;
import java.util.List;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;

public class InstallActivity extends CariocaFullscreenActivity {
    private static final String CHANNEL_ID = "game_download_channel";
    private static final int NOTIFICATION_ID = 1;
    private static final int PERMISSION_REQUEST_CODE = 1001;

    RoundCornerProgressBar progressbar;
    File folder;
    private NotificationManagerCompat notificationManager;
    private NotificationCompat.Builder notificationBuilder;
    private Handler mainHandler;
    private boolean isDownloadInProgress = false;
    private static boolean isToastShown = false;
    private static final String CACHE_SHA256 = "5557fea158e68d418591e4d1f8faba2557e3e57ae6d7ab6949eed711dbe289fa";

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        mainHandler = new Handler(Looper.getMainLooper());

        createNotificationChannel();
        notificationManager = NotificationManagerCompat.from(this);

        initializeUI();
    }

    

    private void initializeUI() {
        setContentView(R.layout.activity_install);
        progressbar = findViewById(R.id.progress_bar);

        FileDownloader.setup(this);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);

        showStartNotification();
        startDownload();
    }

    private void createNotificationChannel() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            NotificationChannel channel = new NotificationChannel(
                    CHANNEL_ID,
                    "Baixando jogo",
                    NotificationManager.IMPORTANCE_LOW
            );
            channel.setDescription("Notificações de download e instalação do jogo");

            NotificationManager manager = getSystemService(NotificationManager.class);
            if (manager != null) {
                manager.createNotificationChannel(channel);
            }
        }
    }

    private void showStartNotification() {
        Intent intent = new Intent(this, InstallActivity.class);
        intent.setFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK);
        PendingIntent pendingIntent = PendingIntent.getActivity(this, 0, intent,
                PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);

        notificationBuilder = new NotificationCompat.Builder(this, CHANNEL_ID)
                .setContentTitle("Baixando jogo")
                .setContentText("Preparando o download...")
                .setSmallIcon(R.mipmap.ic_launcher)
                .setContentIntent(pendingIntent)
                .setPriority(NotificationCompat.PRIORITY_LOW)
                .setOngoing(true)
                .setOnlyAlertOnce(true)
                .setProgress(0, 0, true);

        if (notificationManager.areNotificationsEnabled()) {
            notificationManager.notify(NOTIFICATION_ID, notificationBuilder.build());
        }
    }

    private void updateNotification(String title, String text, int progress, int maxProgress, boolean indeterminate) {
        if (notificationBuilder != null) {
            notificationBuilder
                    .setContentTitle(title)
                    .setContentText(text)
                    .setProgress(maxProgress, progress, indeterminate);

            if (notificationManager.areNotificationsEnabled()) {
                notificationManager.notify(NOTIFICATION_ID, notificationBuilder.build());
            }
        }
    }

    private void showCompletionNotification() {
        Intent intent = new Intent(this, MainActivity.class);
        intent.setFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK);
        PendingIntent pendingIntent = PendingIntent.getActivity(this, 0, intent,
                PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);

        NotificationCompat.Builder builder = new NotificationCompat.Builder(this, CHANNEL_ID)
                .setContentTitle("Instalação concluída")
                .setContentText("Jogo instalado com sucesso!")
                .setSmallIcon(R.mipmap.ic_launcher)
                .setContentIntent(pendingIntent)
                .setPriority(NotificationCompat.PRIORITY_DEFAULT)
                .setAutoCancel(true);

        if (notificationManager.areNotificationsEnabled()) {
            notificationManager.notify(NOTIFICATION_ID + 1, builder.build());
        }
    }

    private void returnToMainActivity() {
        startActivity(new Intent(this, MainActivity.class));
        finish();
    }

    private String formatBytes(long bytes) {
        return bytes <= 0 ? "0 MB" : Util.bytesIntoHumanReadable(bytes);
    }

    private void updateInstallProgress(String stage, String fileName, int progress,
                                       long downloadedBytes, long totalBytes) {
        mainHandler.post(() -> {
            TextView stageView = findViewById(R.id.loading_text);
            TextView fileView = findViewById(R.id.loading_file);
            TextView sizeView = findViewById(R.id.loading_percent);
            RoundCornerProgressBar bar = findViewById(R.id.progress_bar);

            if (stageView != null)
                stageView.setText(stage);
            if (fileView != null) {
                String visibleName = fileName == null || fileName.trim().isEmpty()
                        ? "preparando..." : fileName;
                fileView.setText("Baixando: " + visibleName + " (" +
                        Math.max(0, Math.min(100, progress)) + "%)");
            }
            if (sizeView != null) {
                sizeView.setText(formatBytes(downloadedBytes) + " de " +
                        formatBytes(totalBytes));
            }
            if (bar != null)
                bar.setProgress(Math.max(0, Math.min(100, progress)));
        });
    }

    private void updateExtractionProgress(String fileName, int progress,
                                          long extractedBytes, long totalBytes) {
        updateInstallProgress("Extraindo arquivos", fileName, progress,
                extractedBytes, totalBytes);
    }

    public void startDownload() {
        if (isDownloadInProgress) {
            return;
        }
        isDownloadInProgress = true;

        if (!Api.isStorageAvailable()) {
            safeShowToast("Armazenamento externo indisponível");
            returnToMainActivity();
            return;
        }

        folder = new File(Api.GAME_CACHE_PATH);
        if (!folder.exists() && !folder.mkdirs()) {
            safeShowToast("Não foi possível criar a pasta de download");
            returnToMainActivity();
            return;
        }

        String url = Api.GAME_CACHE_ZIP;
        if (url != null && url.endsWith(".json")) {
            updateInstallProgress("Baixando arquivos", "lista de arquivos...", 0, 0, 0);
            updateNotification("Baixando jogo", "Carregando lista de arquivos...", 0, 100, true);
            downloadFromManifest(url, folder);
            return;
        }
        updateInstallProgress("Atualizando arquivos", "cache.zip", 0, 0, 0);
        createDownloadTask(url, folder.getPath()).start();

        updateNotification("Baixando jogo", "Iniciando download...", 0, 100, true);
    }

    private java.net.HttpURLConnection openWithRedirects(String urlStr) throws IOException {
        String current = urlStr;
        for (int hop = 0; hop < 8; hop++) {
            java.net.HttpURLConnection conn = (java.net.HttpURLConnection) new java.net.URL(current).openConnection();
            conn.setInstanceFollowRedirects(false);
            conn.setConnectTimeout(25000);
            conn.setReadTimeout(60000);
            conn.setRequestProperty("User-Agent", "CariocaBrasilLauncher/1.1");
            int code = conn.getResponseCode();
            if (code == 301 || code == 302 || code == 303 || code == 307 || code == 308) {
                String loc = conn.getHeaderField("Location");
                conn.disconnect();
                if (loc == null || loc.isEmpty()) throw new IOException("Redirect sem destino: " + current);
                current = new java.net.URL(new java.net.URL(current), loc).toString();
                continue;
            }
            if (code < 200 || code >= 300) {
                conn.disconnect();
                throw new IOException("HTTP " + code + " em " + current);
            }
            return conn;
        }
        throw new IOException("Muitos redirecionamentos em " + urlStr);
    }

    private String fetchTextUrl(String urlStr) throws IOException {
        java.net.HttpURLConnection conn = openWithRedirects(urlStr);
        try (InputStream in = new BufferedInputStream(conn.getInputStream());
             java.io.ByteArrayOutputStream out = new java.io.ByteArrayOutputStream()) {
            byte[] buf = new byte[16384];
            int n;
            while ((n = in.read(buf)) != -1) out.write(buf, 0, n);
            return out.toString("UTF-8");
        } finally {
            conn.disconnect();
        }
    }

    private void downloadFromManifest(final String manifestUrl, final File outputDir) {
        new Thread(() -> {
            try {
                String outputRoot = outputDir.getCanonicalPath() + File.separator;
                String jsonText = fetchTextUrl(manifestUrl);
                org.json.JSONArray arr = new org.json.JSONObject(jsonText).getJSONArray("files");

                List<String> paths = new ArrayList<>();
                List<String> urls = new ArrayList<>();
                List<Long> sizes = new ArrayList<>();
                long totalBytes = 0L;

                for (int i = 0; i < arr.length(); i++) {
                    org.json.JSONObject item = arr.getJSONObject(i);
                    String relPath = item.optString("path", "").replace('\\', '/');
                    while (relPath.startsWith("/")) relPath = relPath.substring(1);
                    String fileUrl = item.optString("url", "");
                    long fileSize = item.optLong("size", 0L);
                    if (relPath.isEmpty() || fileUrl.isEmpty()) continue;
                    if (relPath.equalsIgnoreCase("SAMP/settings.ini")
                            || relPath.equalsIgnoreCase("SAMP/serv.ini")
                            || relPath.equalsIgnoreCase(".bc_dados.json")
                            || relPath.equalsIgnoreCase(".bc2_estado")) {
                        continue;
                    }
                    paths.add(relPath);
                    urls.add(fileUrl);
                    sizes.add(fileSize);
                    if (fileSize > 0L) totalBytes += fileSize;
                }

                if (paths.isEmpty()) {
                    throw new IOException("Lista de arquivos vazia.");
                }

                long downloadedBytes = 0L;
                long lastUiUpdate = 0L;
                byte[] buffer = new byte[65536];

                for (int i = 0; i < paths.size(); i++) {
                    if (isFinishing() || isDestroyed()) {
                        isDownloadInProgress = false;
                        return;
                    }
                    String relPath = paths.get(i);
                    String fileUrl = urls.get(i);
                    long expectedSize = sizes.get(i);

                    File target = new File(outputDir, relPath);
                    String targetCanon = target.getCanonicalPath();
                    if (!targetCanon.startsWith(outputRoot)) {
                        throw new IOException("Caminho inválido no manifesto: " + relPath);
                    }

                    if (target.isFile() && expectedSize > 0L && target.length() == expectedSize) {
                        downloadedBytes += expectedSize;
                        continue;
                    }

                    File parent = target.getParentFile();
                    if (parent != null && !parent.exists() && !parent.mkdirs()) {
                        throw new IOException("Não foi possível criar pasta: " + parent.getAbsolutePath());
                    }

                    File tmp = new File(parent, target.getName() + ".part");
                    long baseBeforeFile = downloadedBytes;
                    IOException lastErr = null;
                    boolean ok = false;

                    for (int attempt = 0; attempt < 3 && !ok; attempt++) {
                        downloadedBytes = baseBeforeFile;
                        java.net.HttpURLConnection conn = null;
                        try {
                            conn = openWithRedirects(fileUrl);
                            try (InputStream in = new BufferedInputStream(conn.getInputStream());
                                 OutputStream out = new BufferedOutputStream(new FileOutputStream(tmp))) {
                                int n;
                                while ((n = in.read(buffer)) != -1) {
                                    if (isFinishing() || isDestroyed()) {
                                        isDownloadInProgress = false;
                                        return;
                                    }
                                    out.write(buffer, 0, n);
                                    downloadedBytes += n;
                                    long now = System.currentTimeMillis();
                                    if (now - lastUiUpdate >= 200L) {
                                        lastUiUpdate = now;
                                        int pct = totalBytes > 0L
                                                ? (int) Math.min(99L, downloadedBytes * 100L / totalBytes)
                                                : (i * 100 / paths.size());
                                        updateInstallProgress("Baixando arquivos", relPath, pct, downloadedBytes, totalBytes);
                                        updateNotification("Baixando jogo", relPath + " (" + pct + "%)", pct, 100, false);
                                    }
                                }
                                out.flush();
                            }
                            if (target.exists() && !target.delete()) {
                                // tenta sobrescrever via rename
                            }
                            if (!tmp.renameTo(target)) {
                                try (InputStream in2 = new BufferedInputStream(new java.io.FileInputStream(tmp));
                                     OutputStream out2 = new BufferedOutputStream(new FileOutputStream(target))) {
                                    int n2;
                                    while ((n2 = in2.read(buffer)) != -1) out2.write(buffer, 0, n2);
                                    out2.flush();
                                }
                                tmp.delete();
                            }
                            ok = true;
                        } catch (IOException ex) {
                            lastErr = ex;
                            if (tmp.exists()) tmp.delete();
                            try { Thread.sleep(1200L); } catch (InterruptedException ignored) {}
                        } finally {
                            if (conn != null) conn.disconnect();
                        }
                    }

                    if (!ok) {
                        throw lastErr != null ? lastErr : new IOException("Falha ao baixar " + relPath);
                    }
                }

                // Garante SAMP/fonts/arial_bold.ttf caso só exista em fonts/arial_bold.ttf
                File sampFont = new File(outputDir, "SAMP/fonts/arial_bold.ttf");
                File rootFont = new File(outputDir, "fonts/arial_bold.ttf");
                if (!sampFont.isFile() && rootFont.isFile()) {
                    File sfParent = sampFont.getParentFile();
                    if (sfParent != null && !sfParent.exists()) sfParent.mkdirs();
                    try (InputStream in = new BufferedInputStream(new java.io.FileInputStream(rootFont));
                         OutputStream out = new BufferedOutputStream(new FileOutputStream(sampFont))) {
                        int n;
                        while ((n = in.read(buffer)) != -1) out.write(buffer, 0, n);
                        out.flush();
                    }
                }

                File[] archives = {
                        new File(Api.GAME_TEXDB_PATH, "gta3.img"),
                        new File(Api.GAME_TEXDB_PATH, "gta_int.img"),
                        new File(Api.GAME_TEXDB_PATH, "player.img")
                };
                for (File archive : archives) {
                    if (!archive.isFile() || archive.length() <= 1_000_000L) {
                        throw new IOException("Arquivo principal ausente: " + archive.getName());
                    }
                }

                createFteamFile(outputDir.getPath());
                createVersionFile(outputDir.getPath());

                final long finalTotal = Math.max(downloadedBytes, totalBytes);
                isDownloadInProgress = false;
                mainHandler.post(() -> {
                    updateInstallProgress("Atualização concluída", "Download concluído", 100, finalTotal, finalTotal);
                    updateNotification("Sucesso", "Download concluído", 100, 100, false);
                    afterDownload();
                });
            } catch (Exception e) {
                isDownloadInProgress = false;
                android.util.Log.e("InstallActivity", "Erro ao baixar arquivos do manifesto", e);
                mainHandler.post(() -> {
                    updateNotification("Erro", "Erro no download", 0, 100, false);
                    showInstallError("Falha ao baixar o cache: " + e.getMessage());
                });
            }
        }, "CariocaManifestDownloader").start();
    }

    private BaseDownloadTask createDownloadTask(String url, String path) {
        return FileDownloader.getImpl().create(url)
                .setPath(path + "/cache.zip")
                .setCallbackProgressTimes(100)
                .setMinIntervalUpdateSpeed(100)
                .setListener(new FileDownloadSampleListener() {

                    @Override
                    protected void pending(BaseDownloadTask task, int soFarBytes, int totalBytes) {
                        updateNotification("Baixando jogo", "Preparando o download...", 0, 100, true);
                    }

                    @Override
                    protected void progress(BaseDownloadTask task, int soFarBytes, int totalBytes) {
                        if (totalBytes <= 0) return;

                        long progressPercent = soFarBytes * 100L / totalBytes;
                        updateInstallProgress("Atualizando arquivos", "cache.zip",
                                (int) progressPercent, soFarBytes, totalBytes);

                        updateNotification("Baixando jogo",
                                "Download: " + formatBytes(soFarBytes) + " / " + formatBytes(totalBytes),
                                (int) progressPercent, 100, false);
                    }

                    @Override
                    protected void error(BaseDownloadTask task, Throwable e) {
                        isDownloadInProgress = false;
                        android.util.Log.e("InstallActivity", "Erro no download do cache", e);
                        updateNotification("Erro", "Erro no download", 0, 100, false);
                        showInstallError("Falha ao baixar o cache. Confira sua conexão e tente novamente.");
                    }

                    @Override
                    protected void connected(BaseDownloadTask task, String et, boolean isContinue, int soFarBytes, int totalBytes) {
                        updateNotification("Baixando jogo", "Conectado ao servidor", 0, 100, true);
                    }

                    @Override
                    protected void completed(BaseDownloadTask task) {
                        isDownloadInProgress = false;
                        updateInstallProgress("Atualizando arquivos", "preparando arquivos", 0, 0, 0);
                        updateNotification("Baixando jogo", "Download concluído, extraindo...", 100, 100, false);
                        UnZipCache();
                    }
                });
    }

    public void UnZipCache(){
        final String inputFilePath = Api.GAME_CACHE_PATH + "/cache.zip";
        final String outputPath = Api.GAME_CACHE_PATH;

        new Thread(() -> {
            try {
                File zipFile = new File(inputFilePath);
                if (!zipFile.exists()) {
                    throw new Exception("Arquivo ZIP não encontrado: " + inputFilePath);
                }

                File outputDir = new File(outputPath);
                if (!outputDir.exists() && !outputDir.mkdirs()) {
                    throw new Exception("Não foi possível criar o diretório de destino: " + outputPath);
                }

                // verifyCacheSha256(zipFile); // usando cache.zip proprio do Drive
                long extractedTotalBytes = extractZipWithProgress(zipFile, outputDir);

                File[] archives = {
                        new File(Api.GAME_TEXDB_PATH, "gta3.img"),
                        new File(Api.GAME_TEXDB_PATH, "gta_int.img"),
                        new File(Api.GAME_TEXDB_PATH, "player.img")
                };
                File gameDat = new File(outputDir, "SAMP/gta.dat");
                File font = new File(outputDir, "SAMP/fonts/arial_bold.ttf");
                boolean archivesOk = true;
                for (File archive : archives) {
                    if (!archive.isFile() || archive.length() <= 1_000_000L) {
                        archivesOk = false;
                        break;
                    }
                }
                if (!archivesOk || !gameDat.isFile() || gameDat.length() <= 64L || !font.isFile()) {
                    throw new IOException("Cache incompleto: faltam arquivos essenciais");
                }

                createFteamFile(outputPath);
                createVersionFile(outputPath);
                if (zipFile.exists() && !zipFile.delete()) {
                    android.util.Log.w("InstallActivity", "Não foi possível remover o cache.zip após a extração");
                }

                mainHandler.post(() -> {
                    updateInstallProgress("Atualização concluída", "Download concluído", 100,
                            extractedTotalBytes, extractedTotalBytes);
                    updateNotification("Sucesso", "Extração concluída", 100, 100, false);
                    afterDownload();
                });
            } catch (Exception e) {
                mainHandler.post(() -> {
                    android.util.Log.e("InstallActivity", "Erro no cache", e);
                    updateNotification("Erro", "Erro no cache", 0, 100, false);
                    showInstallError("Erro ao preparar o cache: " + e.getMessage());
                });
            }
        }, "NexionCacheExtraction").start();
    }

    private long extractZipWithProgress(File zipFile, File outputDir) throws Exception {
        String outputRoot = outputDir.getCanonicalPath() + File.separator;
        List<ZipEntry> entries = new ArrayList<>();
        long totalBytes = 0L;

        try (ZipFile archive = new ZipFile(zipFile)) {
            java.util.Enumeration<? extends ZipEntry> enumeration = archive.entries();
            while (enumeration.hasMoreElements()) {
                ZipEntry entry = enumeration.nextElement();
                entries.add(entry);
                if (!entry.isDirectory() && entry.getSize() > 0)
                    totalBytes += entry.getSize();
            }

            long extractedBytes = 0L;
            int lastProgress = -1;
            for (ZipEntry entry : entries) {
                String entryName = entry.getName().replace('\\', '/');
                if (entryName.equals("cache/") || entryName.equals("cache")) continue;
                if (entryName.startsWith("cache/files/")) {
                    entryName = entryName.substring("cache/files/".length());
                } else if (entryName.startsWith("files/")) {
                    entryName = entryName.substring("files/".length());
                } else if (entryName.startsWith("cache/")) {
                    entryName = entryName.substring("cache/".length());
                }
                if (entryName.isEmpty()) continue;
                if (entryName.startsWith("TEXDB/")) {
                    entryName = "texdb/" + entryName.substring("TEXDB/".length());
                } else if (entryName.equals("TEXDB")) {
                    entryName = "texdb";
                }
                if (entryName.equalsIgnoreCase("texdb/gta3.img")) entryName = "texdb/gta3.img";
                else if (entryName.equalsIgnoreCase("texdb/gta_int.img")) entryName = "texdb/gta_int.img";
                else if (entryName.equalsIgnoreCase("texdb/player.img")) entryName = "texdb/player.img";
                // Nao importar credenciais ou alterar nickname e configuracoes locais.
                if (entryName.equalsIgnoreCase("SAMP/settings.ini") || entryName.equalsIgnoreCase("SAMP/serv.ini") ||
                        entryName.equalsIgnoreCase(".bc_dados.json") || entryName.equalsIgnoreCase(".bc2_estado")) continue;
                File target = new File(outputDir, entryName);
                // Preferências, bancos, logs e arquivos de sessão existentes não são sobrescritos.
                String safeLower = entryName.toLowerCase(java.util.Locale.ROOT);
                if (target.exists() && (safeLower.endsWith(".ini") || safeLower.endsWith(".db") ||
                        safeLower.endsWith(".sqlite") || safeLower.endsWith(".sqlite3") ||
                        safeLower.endsWith(".json") || safeLower.endsWith(".log"))) continue;
                String targetPath = target.getCanonicalPath();
                if (!targetPath.equals(outputDir.getCanonicalPath()) &&
                        !targetPath.startsWith(outputRoot)) {
                    throw new IOException("Entrada ZIP inválida: " + entryName);
                }

                if (entry.isDirectory()) {
                    if (!target.exists() && !target.mkdirs())
                        throw new IOException("Não foi possível criar: " + targetPath);
                    continue;
                }

                File parent = target.getParentFile();
                if (parent != null && !parent.exists() && !parent.mkdirs())
                    throw new IOException("Não foi possível criar: " + parent.getAbsolutePath());

                try (InputStream input = new BufferedInputStream(archive.getInputStream(entry));
                     OutputStream output = new BufferedOutputStream(new FileOutputStream(target))) {
                    byte[] buffer = new byte[64 * 1024];
                    int count;
                    while ((count = input.read(buffer)) != -1) {
                        output.write(buffer, 0, count);
                        extractedBytes += count;
                        int progress = totalBytes > 0
                                ? (int) Math.min(99L, extractedBytes * 100L / totalBytes)
                                : 0;
                        if (progress != lastProgress) {
                            lastProgress = progress;
                            String visibleName = entryName.replace('\\', '/');
                            updateExtractionProgress(visibleName, progress,
                                    extractedBytes, totalBytes);
                            updateNotification("Extração", "Baixando: " + visibleName,
                                    progress, 100, false);
                        }
                    }
                    output.flush();
                }
            }

            updateExtractionProgress("concluindo arquivos", 100, totalBytes, totalBytes);
            updateNotification("Extração", "Arquivos extraídos", 100, 100, false);
            return totalBytes;
        }
    }

    private void verifyCacheSha256(File zip) throws Exception {
        updateInstallProgress("Verificando arquivo", "cache.zip", 0, 0, zip.length());
        java.security.MessageDigest digest = java.security.MessageDigest.getInstance("SHA-256");
        try (InputStream input = new BufferedInputStream(new java.io.FileInputStream(zip))) {
            byte[] buffer = new byte[1024 * 1024];
            int count;
            while ((count = input.read(buffer)) != -1) digest.update(buffer, 0, count);
        }
        StringBuilder hex = new StringBuilder();
        for (byte b : digest.digest()) hex.append(String.format(java.util.Locale.US, "%02x", b & 0xff));
        if (!CACHE_SHA256.equals(hex.toString())) {
            // Excluir apenas o arquivo de download danificado; nao mexer no cache existente.
            if (!zip.delete()) android.util.Log.w("InstallActivity", "Nao foi possivel remover ZIP invalido");
            throw new IOException("download incompleto ou inválido; tente novamente");
        }
    }

    private void showInstallError(String message) {
        mainHandler.post(() -> {
            if (isFinishing() || isDestroyed()) return;
            new android.app.AlertDialog.Builder(this)
                .setTitle("Não foi possível preparar o jogo")
                .setMessage(message)
                .setCancelable(false)
                .setPositiveButton("Tentar novamente", (dialog, which) -> startDownload())
                .setNegativeButton("Voltar", (dialog, which) -> { setResult(RESULT_CANCELED); finish(); })
                .show();
        });
    }

    private void createFteamFile(String outputPath) {
        try {
            File fteamFile = new File(outputPath, "fteam.txt");
            java.io.FileWriter writer = new java.io.FileWriter(fteamFile);
            writer.write("created by fteam (ferkus team)");
            writer.close();
        } catch (Exception e) {
            e.printStackTrace();
        }
    }

    private void createVersionFile(String outputPath) {
        try {
            File versionFile = new File(outputPath, "version.txt");
            java.io.FileWriter writer = new java.io.FileWriter(versionFile);
            writer.write("1.0.0");
            writer.close();
        } catch (Exception e) {
            e.printStackTrace();
        }
    }

    public void afterDownload(){
        
        String gamePath = Api.GAME_CACHE_PATH;
        createFteamFile(gamePath);
        createVersionFile(gamePath);

        showCompletionNotification();
        safeShowToast("Jogo instalado com sucesso!");
        mainHandler.postDelayed(() -> {
            setResult(RESULT_OK);
            returnToMainActivity();
        }, 1000);
    }

    private void safeShowToast(String message) {
        if (isToastShown) return;
        isToastShown = true;

        mainHandler.post(() -> {
            try {
                Toast.makeText(InstallActivity.this, message, Toast.LENGTH_SHORT).show();
                mainHandler.postDelayed(() -> isToastShown = false, 2000);
            } catch (Exception e) {
                isToastShown = false;
            }
        });
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        if (isDownloadInProgress) {
            FileDownloader.getImpl().pauseAll();
        }
        if (notificationManager != null) {
            notificationManager.cancel(NOTIFICATION_ID);
        }
        if (mainHandler != null) {
            mainHandler.removeCallbacksAndMessages(null);
        }
    }
}
