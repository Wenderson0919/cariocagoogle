package com.nexion.launcher.activity;

import android.content.Context;
import com.nexion.launcher.api.Api;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.IOException;
import java.nio.file.Files;
import java.security.MessageDigest;

/** Complemento de arquivo, nunca altera um arquivo já existente. */
final class CompatCutscene {
    static final long SIZE = 16029696L;
    static final String SHA256 = "2c14266a47364899b654c224571773483b1127e878ca49a86662af59ee3edc3c";
    private CompatCutscene() {}

    static void prepare(Context context) throws Exception {
        prepareCustomPedIfp(context);
        File dir = new File(Api.GAME_TEXDB_PATH);
        if (!dir.isDirectory() && !dir.mkdirs()) throw new IOException("Pasta texdb indisponível");
        File dst = new File(dir, "cutscene.img");
        if (dst.exists()) { checkExisting(dst); return; }
        // Temp exclusivo no mesmo filesystem; só o nosso próprio temp é removido.
        File tmp = File.createTempFile(".ic-cutscene-", ".tmp", dir);
        try {
            MessageDigest digest = MessageDigest.getInstance("SHA-256");
            long size = 0;
            try (InputStream in = context.getAssets().open("compat/nexion_cutscene.img");
                 FileOutputStream out = new FileOutputStream(tmp)) {
                byte[] b = new byte[65536]; int n;
                while ((n = in.read(b)) != -1) { out.write(b, 0, n); digest.update(b, 0, n); size += n; }
                out.getFD().sync();
            }
            if (size != SIZE || !hex(digest.digest()).equals(SHA256)) throw new IOException("Recurso de compatibilidade inválido");
            // Sem REPLACE_EXISTING: não é permitido substituir um arquivo pré-existente.
            try { Files.move(tmp.toPath(), dst.toPath()); }
            catch (java.nio.file.FileAlreadyExistsException race) { checkExisting(dst); }
        } finally {
            if (tmp.exists() && !tmp.delete()) android.util.Log.w("ICCompat", "Não foi possível remover arquivo temporário próprio");
        }
    }
    private static void checkExisting(File f) throws Exception {
        if (!f.isFile() || f.length() < 8) throw new IOException("cutscene.img existente está inválido; não foi alterado");
        try (FileInputStream in = new FileInputStream(f)) {
            if (in.read() != 'V' || in.read() != 'E' || in.read() != 'R' || in.read() != '2')
                throw new IOException("cutscene.img existente não tem formato IMG; não foi alterado");
        }
    }
    private static String hex(byte[] a) {
        StringBuilder s = new StringBuilder(a.length * 2);
        for (byte b : a) s.append(String.format(java.util.Locale.ROOT, "%02x", b & 255));
        return s.toString();
    }

    private static void prepareCustomPedIfp(Context context) {
        try {
            File animDir = new File(Api.GAME_CACHE_PATH, "anim");
            if (!animDir.isDirectory() && !animDir.mkdirs()) return;
            File dst = new File(animDir, "ped.ifp");
            if (dst.isFile() && dst.length() == 1433248L) return;
            File tmp = File.createTempFile(".ic-ped-", ".tmp", animDir);
            try {
                try (InputStream in = context.getAssets().open("imperio_sprint/ped.ifp");
                     FileOutputStream out = new FileOutputStream(tmp)) {
                    byte[] b = new byte[65536]; int n;
                    while ((n = in.read(b)) != -1) out.write(b, 0, n);
                    out.getFD().sync();
                }
                Files.move(tmp.toPath(), dst.toPath(), java.nio.file.StandardCopyOption.REPLACE_EXISTING);
            } finally {
                if (tmp.exists()) tmp.delete();
            }
        } catch (Exception e) {
            android.util.Log.w("ICCompat", "Aviso ao copiar ped.ifp customizado", e);
        }
    }
}
