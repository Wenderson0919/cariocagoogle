package com.nexion.online;

import android.app.Activity;
import com.google.firebase.FirebaseApp;
import com.google.firebase.FirebaseOptions;
import com.google.firebase.auth.FirebaseAuth;
import com.google.firebase.auth.FirebaseUser;
import com.google.firebase.auth.UserInfo;
import java.net.URL;
import java.net.HttpURLConnection;
import java.net.URLEncoder;
import java.nio.charset.StandardCharsets;
import java.security.SecureRandom;
import org.json.JSONObject;

final class CariocaGameAuth {
    interface Result { void finish(String proof); }
    private static final String DATABASE = "https://carioca-brasil-default-rtdb.firebaseio.com";
    private static final SecureRandom RANDOM = new SecureRandom();
    private static FirebaseAuth auth(Activity activity) {
        FirebaseApp app;
        try { app = FirebaseApp.getInstance("carioca"); }
        catch (IllegalStateException missing) {
            FirebaseOptions options = new FirebaseOptions.Builder()
                .setApplicationId(activity.getString(R.string.carioca_firebase_app_id).trim())
                .setApiKey(activity.getString(R.string.carioca_firebase_api_key).trim())
                .setProjectId(activity.getString(R.string.carioca_firebase_project_id).trim()).build();
            app = FirebaseApp.initializeApp(activity.getApplicationContext(), options, "carioca");
        }
        return FirebaseAuth.getInstance(app);
    }
    static void claim(Activity activity, String ticket, Result callback) {
        if (ticket == null || !ticket.matches("[A-Za-z0-9_-]{20}")) { callback.finish(null); return; }
        try {
            FirebaseUser user = auth(activity).getCurrentUser();
            if (user == null) { callback.finish(null); return; }
            boolean google = false;
            for (UserInfo info : user.getProviderData()) if ("google.com".equals(info.getProviderId())) google = true;
            if (!google) { callback.finish(null); return; }
            final String uid = user.getUid();
            user.getIdToken(false).addOnCompleteListener(activity, task -> {
                if (!task.isSuccessful() || task.getResult() == null || task.getResult().getToken() == null) { callback.finish(null); return; }
                final String token = task.getResult().getToken();
                new Thread(() -> {
                    String result = null;
                    HttpURLConnection connection = null;
                    try {
                        byte[] bytes = new byte[32]; RANDOM.nextBytes(bytes);
                        StringBuilder hex = new StringBuilder(64);
                        for (byte b : bytes) { int n=b&255; hex.append("0123456789abcdef".charAt(n>>>4)); hex.append("0123456789abcdef".charAt(n&15)); }
                        String proof=hex.toString();
                        URL url = new URL(DATABASE + "/loginClaims/" + ticket + ".json?auth=" + URLEncoder.encode(token,"UTF-8"));
                        connection=(HttpURLConnection)url.openConnection();
                        connection.setInstanceFollowRedirects(false);
                        connection.setConnectTimeout(10000); connection.setReadTimeout(10000);
                        connection.setRequestMethod("PUT"); connection.setDoOutput(true);
                        connection.setRequestProperty("Content-Type","application/json; charset=utf-8");
                        byte[] payload=new JSONObject().put("uid",uid).put("proof",proof).toString().getBytes(StandardCharsets.UTF_8);
                        connection.setFixedLengthStreamingMode(payload.length);
                        try(java.io.OutputStream out=connection.getOutputStream()){out.write(payload);}
                        if(connection.getResponseCode()==200) result=proof;
                    } catch(Exception ignored) { /* Never log tokens, proofs, or request URLs. */ }
                    finally { if(connection!=null) connection.disconnect(); }
                    final String value=result;
                    activity.runOnUiThread(() -> callback.finish(value));
                }, "carioca-auth").start();
            });
        } catch(Exception ignored) { callback.finish(null); }
    }
}
