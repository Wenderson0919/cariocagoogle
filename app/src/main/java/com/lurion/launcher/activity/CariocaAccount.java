package com.nexion.launcher.activity;

import android.app.AlertDialog;
import android.app.Dialog;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Paint;
import android.util.Log;
import android.view.View;
import android.widget.*;
import com.nexion.online.R;
import com.google.firebase.FirebaseApp;
import com.google.firebase.FirebaseOptions;
import com.google.firebase.auth.*;
import com.google.android.gms.auth.api.signin.*;
import com.google.android.gms.common.api.ApiException;
import com.google.android.gms.common.api.CommonStatusCodes;
import com.google.android.gms.tasks.Task;

/** Google/Firebase SDK authentication for the launcher. No provider passwords collected. */
final class CariocaAccount {
    private static final String TAG = "CariocaAccount";
    private static final int GOOGLE_REQUEST = 7301;
    private static final int TERMS_VERSION = 1;
    private final MainActivity activity;
    private final SharedPreferences prefs;
    private FirebaseAuth auth;
    private Dialog dialog;
    private AlertDialog termsDialog;
    private CariocaLoginVideo video;
    private CheckBox consent;
    private View googleButton;
    private boolean busy;
    private boolean pendingConsent;
    private boolean migrationChecked;

    CariocaAccount(MainActivity a) {
        activity = a;
        prefs = a.getSharedPreferences("carioca_login_terms", 0);
    }
    private String str(int id) { return activity.getString(id).trim(); }
    private void message(String s) { if (!activity.isFinishing() && !activity.isDestroyed()) Toast.makeText(activity,s,Toast.LENGTH_LONG).show(); }
    private boolean configured() {
        return !str(R.string.carioca_firebase_app_id).isEmpty() && !str(R.string.carioca_firebase_api_key).isEmpty() && !str(R.string.carioca_firebase_project_id).isEmpty() && !str(R.string.carioca_google_web_client).isEmpty();
    }
    private boolean init() {
        if (auth != null) return true;
        if (!configured()) return false;
        try {
            FirebaseApp app;
            try { app = FirebaseApp.getInstance("carioca"); }
            catch (IllegalStateException e) {
                FirebaseOptions options = new FirebaseOptions.Builder().setApplicationId(str(R.string.carioca_firebase_app_id)).setApiKey(str(R.string.carioca_firebase_api_key)).setProjectId(str(R.string.carioca_firebase_project_id)).build();
                app = FirebaseApp.initializeApp(activity.getApplicationContext(),options,"carioca");
            }
            auth = FirebaseAuth.getInstance(app);
            return true;
        } catch (Exception e) {
            Log.e(TAG, "Firebase init failed", e);
            return false;
        }
    }
    private FirebaseUser googleUser() {
        if (!init()) return null;
        FirebaseUser user = auth.getCurrentUser();
        if (user == null) return null;
        for (UserInfo provider : user.getProviderData()) if ("google.com".equals(provider.getProviderId())) return user;
        return null;
    }
    boolean hasGoogleAccount() { return googleUser() != null; }
    String accountUid() { FirebaseUser user = googleUser(); return user == null ? "" : user.getUid(); }
    boolean canEnter() {
        FirebaseUser u = googleUser();
        return u != null && prefs.getInt("terms_" + u.getUid(), 0) == TERMS_VERSION;
    }
    private boolean validName(String n) { return n != null && n.length() >= 3 && n.length() <= 20 && n.matches("[A-Za-z]+_[A-Za-z]+") && !"Name_Surname".equalsIgnoreCase(n); }
    String playerName() {
        FirebaseUser u = googleUser();
        if (u == null) return "";
        String n = prefs.getString("name_" + u.getUid(), "");
        return validName(n) ? n : "";
    }
    boolean savePlayerName(String n) {
        FirebaseUser u = googleUser();
        return u != null && canEnter() && validName(n) && prefs.edit().putString("name_" + u.getUid(), n).commit();
    }
    // One-time migration of the existing local nickname only for a previously signed-in session.
    // A nickname is not proof of server account ownership.
    void migrateExistingPlayer(String legacyName) {
        if (migrationChecked) return;
        migrationChecked = true;
        if (prefs.getBoolean("migration_done", false)) return;
        FirebaseUser u = googleUser();
        SharedPreferences.Editor e = prefs.edit().putBoolean("migration_done", true);
        if (u != null && playerName().isEmpty() && validName(legacyName)) e.putString("name_" + u.getUid(), legacyName);
        e.commit();
    }
    void show() {
        if (activity.isFinishing() || activity.isDestroyed()) return;
        if (dialog != null && dialog.isShowing()) return;
        dialog = CariocaFullscreen.dialog(activity, android.R.style.Theme_Material_NoActionBar_Fullscreen);
        dialog.setContentView(R.layout.carioca_account);
        dialog.setCancelable(true);
        dialog.setCanceledOnTouchOutside(false);
        dialog.setOnCancelListener(d -> { close(); activity.finish(); });
        video = dialog.findViewById(R.id.carioca_login_video);
        consent = dialog.findViewById(R.id.carioca_terms_accept);
        googleButton = dialog.findViewById(R.id.carioca_google);
        TextView terms = dialog.findViewById(R.id.carioca_terms_link);
        terms.setPaintFlags(terms.getPaintFlags() | Paint.UNDERLINE_TEXT_FLAG);
        terms.setOnClickListener(v -> showTerms());
        consent.setOnCheckedChangeListener((v, checked) -> updateButton());
        googleButton.setOnClickListener(v -> google());
        updateButton();
        dialog.show();
        if (dialog.getWindow() != null) {
            dialog.getWindow().setLayout(-1,-1);
            CariocaFullscreen.apply(dialog.getWindow());
        }
    }
    private void updateButton() {
        if (googleButton == null || consent == null) return;
        googleButton.setEnabled(!busy);
        googleButton.setAlpha(busy ? 0.65f : (consent.isChecked() ? 1f : 0.90f));
        consent.setEnabled(!busy);
    }
    private void showTerms() {
        if (termsDialog != null && termsDialog.isShowing()) return;
        termsDialog = new AlertDialog.Builder(activity).setTitle("Termos e Condições")
            .setMessage(str(R.string.carioca_google_terms_body))
            .setPositiveButton("Aceitar", (d,w) -> { if (consent != null && !busy) consent.setChecked(true); })
            .setNegativeButton("Voltar", null).create();
        termsDialog.show();
    }
    private GoogleSignInClient googleClient() {
        return GoogleSignIn.getClient(
            activity,
            new GoogleSignInOptions.Builder(GoogleSignInOptions.DEFAULT_SIGN_IN)
                .requestIdToken(str(R.string.carioca_google_web_client))
                .requestEmail()
                .build()
        );
    }
    private void google() {
        if (busy) return;
        if (consent != null && !consent.isChecked()) {
            new AlertDialog.Builder(activity)
                .setTitle("Termos e Condições")
                .setMessage("Para entrar com sua conta Google, você precisa aceitar os Termos e Condições.")
                .setPositiveButton("Aceitar e Entrar", (d, w) -> {
                    if (consent != null && !busy) {
                        consent.setChecked(true);
                        google();
                    }
                })
                .setNeutralButton("Ler termos", (d, w) -> showTerms())
                .setNegativeButton("Cancelar", null)
                .show();
            return;
        }
        if (!init()) { message("Login com Google indisponível. Contate o suporte."); return; }
        FirebaseUser current = googleUser();
        // Returning users need only accept the terms for their existing session.
        if (current != null) { acceptAndEnter(current); return; }
        pendingConsent = true;
        busy = true;
        updateButton();
        try {
            GoogleSignInClient client = googleClient();
            activity.startActivityForResult(client.getSignInIntent(), GOOGLE_REQUEST);
        } catch (Exception e) {
            Log.w(TAG, "Native GoogleSignIn intent failed, falling back to Firebase OAuth", e);
            startWebOAuthSignIn();
        }
    }
    private void startWebOAuthSignIn() {
        if (activity.isFinishing() || activity.isDestroyed()) return;
        if (!init()) { failed("Login com Google indisponível."); return; }
        try {
            Task<AuthResult> pending = auth.getPendingAuthResult();
            Task<AuthResult> task;
            if (pending != null) {
                task = pending;
            } else {
                OAuthProvider.Builder provider = OAuthProvider.newBuilder("google.com");
                provider.addCustomParameter("prompt", "select_account");
                task = auth.startActivityForSignInWithProvider(activity, provider.build());
            }
            task.addOnSuccessListener(activity, authResult -> {
                FirebaseUser user = (authResult != null && authResult.getUser() != null)
                    ? authResult.getUser() : googleUser();
                if (user != null && pendingConsent) acceptAndEnter(user);
                else failed("Não foi possível concluir o login com Google.");
            }).addOnFailureListener(activity, e -> {
                Log.e(TAG, "Firebase Google OAuth failed", e);
                String detail = (e != null && e.getMessage() != null && !e.getMessage().isEmpty())
                    ? ("Não foi possível entrar com Google: " + e.getMessage())
                    : "Não foi possível entrar com Google. Tente novamente.";
                failed(detail);
            });
        } catch (Exception e) {
            Log.e(TAG, "Failed to launch Firebase Google OAuth", e);
            failed("Não foi possível abrir o login com Google.");
        }
    }
    private void acceptAndEnter(FirebaseUser user) {
        if (!prefs.edit().putInt("terms_" + user.getUid(), TERMS_VERSION).putLong("accepted_at_" + user.getUid(), System.currentTimeMillis()).commit()) {
            failed("Não foi possível salvar o aceite. Tente novamente."); return;
        }
        busy = false;
        pendingConsent = false;
        close();
        activity.onCariocaLoginReady();
    }
    private void failed(String s) {
        busy = false;
        pendingConsent = false;
        updateButton();
        if (s != null) message(s);
    }
    boolean result(int request, int result, Intent data) {
        if (request != GOOGLE_REQUEST) return false;
        if (!pendingConsent) { failed(null); return true; }
        if (data == null) {
            if (result == android.app.Activity.RESULT_CANCELED) {
                failed("Login com Google cancelado.");
            } else {
                startWebOAuthSignIn();
            }
            return true;
        }
        try {
            if (!init()) { failed("Login indisponível."); return true; }
            GoogleSignInAccount account = GoogleSignIn.getSignedInAccountFromIntent(data).getResult(ApiException.class);
            String token = (account != null) ? account.getIdToken() : null;
            if (token == null || token.isEmpty()) {
                Log.w(TAG, "GoogleSignIn returned empty ID token, falling back to Firebase OAuth");
                startWebOAuthSignIn();
                return true;
            }
            auth.signInWithCredential(GoogleAuthProvider.getCredential(token, null)).addOnCompleteListener(activity, task -> {
                FirebaseUser user = googleUser();
                if (task.isSuccessful() && user != null && pendingConsent) {
                    acceptAndEnter(user);
                } else {
                    Log.w(TAG, "Firebase signInWithCredential failed, trying OAuth fallback", task.getException());
                    startWebOAuthSignIn();
                }
            });
        } catch (ApiException e) {
            int code = e.getStatusCode();
            Log.w(TAG, "GoogleSignIn ApiException statusCode=" + code, e);
            if (code == GoogleSignInStatusCodes.SIGN_IN_CANCELLED) {
                failed("Login com Google cancelado.");
            } else if (code == CommonStatusCodes.NETWORK_ERROR) {
                failed("Sem conexão com a internet. Verifique sua rede e tente novamente.");
            } else {
                // Status 10 (DEVELOPER_ERROR / SHA-1 diferente no APK compilado), 12500, Play Services indisponível, etc.:
                // Usa automaticamente o fluxo oficial OAuth do Firebase (funciona em qualquer keystore).
                startWebOAuthSignIn();
            }
        } catch (Exception e) {
            Log.e(TAG, "Unexpected error in GoogleSignIn result", e);
            startWebOAuthSignIn();
        }
        return true;
    }
    void changeAccount() {
        if (busy || activity.isFinishing()) return;
        new AlertDialog.Builder(activity).setTitle("Trocar conta")
            .setMessage("Deseja entrar com outra conta Google? Seu progresso no servidor não será apagado por esta ação.")
            .setNegativeButton("Cancelar", null).setPositiveButton("Continuar", (d,w) -> {
                if (init()) auth.signOut();
                try { googleClient().signOut(); } catch (Exception ignored) {}
                pendingConsent = false;
                busy = false;
                activity.onCariocaLoginRequired();
            }).show();
    }
    void setVideoActive(boolean active) {
        if (video != null) video.setActive(active);
    }
    void close() {
        if (video != null) { video.releaseVideo(); video = null; }
        if (termsDialog != null) { termsDialog.dismiss(); termsDialog = null; }
        if (dialog != null) { dialog.dismiss(); dialog = null; }
        consent = null;
        googleButton = null;
    }
}
