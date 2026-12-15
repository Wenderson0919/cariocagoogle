package com.nexion.launcher.activity;

import android.content.Context;
import android.content.res.AssetFileDescriptor;
import android.graphics.SurfaceTexture;
import android.media.MediaPlayer;
import android.util.AttributeSet;
import android.view.Surface;
import android.view.TextureView;
import com.nexion.online.R;

/** Local muted H.264 loop. Static image below remains visible on playback failure. */
public final class CariocaLoginVideo extends TextureView implements TextureView.SurfaceTextureListener {
    private MediaPlayer player;
    private Surface surface;
    private boolean prepared;
    private int videoWidth, videoHeight;
    private void updateCover() {
        setTransform(CariocaFullscreen.videoCover(getWidth(), getHeight(), videoWidth, videoHeight));
    }
    private boolean active = true;
    public CariocaLoginVideo(Context c, AttributeSet attrs) {
        super(c, attrs);
        setOpaque(false);
        setAlpha(0f);
        setSurfaceTextureListener(this);
    }
    @Override public void onSurfaceTextureAvailable(SurfaceTexture texture, int w, int h) {
        releaseVideo();
        try {
            surface = new Surface(texture);
            MediaPlayer mp = new MediaPlayer();
            player = mp;
            try (AssetFileDescriptor afd = getResources().openRawResourceFd(R.raw.carioca_login_animado)) {
                mp.setDataSource(afd.getFileDescriptor(), afd.getStartOffset(), afd.getLength());
            }
            mp.setSurface(surface);
            mp.setVolume(0f, 0f);
            mp.setLooping(true);
            mp.setOnPreparedListener(p -> {
                if (player != p) return;
                prepared = true;
                videoWidth = p.getVideoWidth();
                videoHeight = p.getVideoHeight();
                updateCover();
                setActive(active);
            });
            mp.setOnVideoSizeChangedListener((p, wv, hv) -> {
                if (player == p) { videoWidth = wv; videoHeight = hv; updateCover(); }
            });
            mp.setOnInfoListener((p, what, extra) -> {
                if (player == p && what == MediaPlayer.MEDIA_INFO_VIDEO_RENDERING_START) setAlpha(1f);
                return false;
            });
            mp.setOnErrorListener((p, what, extra) -> {
                if (player == p) releaseVideo();
                return true;
            });
            mp.prepareAsync();
        } catch (Exception ex) { releaseVideo(); }
    }
    public void setActive(boolean value) {
        active = value;
        if (!prepared || player == null) return;
        try {
            if (value && !player.isPlaying()) player.start();
            else if (!value && player.isPlaying()) player.pause();
        } catch (IllegalStateException ex) { releaseVideo(); }
    }
    public void releaseVideo() {
        prepared = false;
        setAlpha(0f);
        MediaPlayer old = player;
        player = null;
        if (old != null) old.release();
        if (surface != null) { surface.release(); surface = null; }
    }
    @Override public void onSurfaceTextureSizeChanged(SurfaceTexture texture, int w, int h) { updateCover(); }
    @Override public boolean onSurfaceTextureDestroyed(SurfaceTexture texture) { releaseVideo(); return true; }
    @Override public void onSurfaceTextureUpdated(SurfaceTexture texture) { }
    @Override protected void onDetachedFromWindow() { releaseVideo(); super.onDetachedFromWindow(); }
}
