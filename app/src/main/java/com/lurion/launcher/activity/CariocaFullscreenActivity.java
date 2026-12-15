package com.nexion.launcher.activity;

import android.os.Bundle;
import androidx.appcompat.app.AppCompatActivity;
import com.nexion.online.R;

public abstract class CariocaFullscreenActivity extends AppCompatActivity {
    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        CariocaFullscreen.apply(getWindow());
    }
    @Override public void setContentView(int layout) {
        super.setContentView(layout);
        CariocaFullscreen.apply(getWindow());
        CariocaFullscreen.coverBackground(findViewById(R.id.main_activity_root));
        CariocaFullscreen.coverBackground(findViewById(R.id.launcher_loading_overlay));
        CariocaFullscreen.coverBackground(findViewById(R.id.background_loader));
    }
    @Override protected void onResume() {
        super.onResume();
        CariocaFullscreen.apply(getWindow());
    }
    @Override public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (focused) CariocaFullscreen.apply(getWindow());
    }
}
