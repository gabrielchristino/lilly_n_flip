package io.github.gabrielchristino.lillyflip;

import android.annotation.SuppressLint;
import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.media.AudioAttributes;
import android.media.AudioFormat;
import android.media.AudioTrack;
import android.view.MotionEvent;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import java.io.File;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;

final class GameView extends SurfaceView implements SurfaceHolder.Callback {
    private static boolean started;             // o nucleo em C e unico no processo
    private static final Object LOCK = new Object();

    private final Layout layout = new Layout();
    private final ByteBuffer rgba = ByteBuffer.allocateDirect(Core.W * Core.H * 4).order(ByteOrder.nativeOrder());
    private final Bitmap screen = Bitmap.createBitmap(Core.W, Core.H, Bitmap.Config.ARGB_8888);
    private final short[] pcm = new short[Core.SAMPLES];
    private final Paint pixels = new Paint(), shape = new Paint(Paint.ANTI_ALIAS_FLAG), label = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF rect = new RectF();
    private volatile int touchKeys, padKeys;
    private volatile boolean running, hidePad;
    private boolean surfaceReady, resumed;
    private int insetL, insetT, insetR, insetB;
    private Thread thread;

    GameView(Context context) {
        super(context);
        synchronized (LOCK) {
            if (!started) { Core.init(new File(context.getFilesDir(), "lilly_flip.sav").getPath()); started = true; }
        }
        pixels.setFilterBitmap(false);
        label.setTextAlign(Paint.Align.CENTER);
        label.setTypeface(Typeface.DEFAULT_BOLD);
        getHolder().addCallback(this);
        setFocusable(true);
        setKeepScreenOn(true);
    }

    // --- ciclo de vida ---
    void resume() { resumed = true; update(); }

    void suspend() {
        resumed = false;
        touchKeys = padKeys = 0;
        update();
        synchronized (LOCK) { Core.pause(); }
    }

    boolean back() { synchronized (LOCK) { return Core.back(); } }

    @Override public void surfaceCreated(SurfaceHolder h) { surfaceReady = true; update(); }
    @Override public void surfaceDestroyed(SurfaceHolder h) { surfaceReady = false; update(); }
    @Override public void surfaceChanged(SurfaceHolder h, int format, int w, int hgt) { relayout(w, hgt); }

    void setInsets(int l, int t, int r, int b) {
        insetL = l; insetT = t; insetR = r; insetB = b;
        if (getWidth() > 0) relayout(getWidth(), getHeight());
    }

    private void relayout(int w, int h) {
        synchronized (layout) {
            layout.compute(insetL, insetT, w - insetR, h - insetB, getResources().getDisplayMetrics().density);
        }
    }

    @SuppressLint("ThreadConstraint")           // SurfaceView existe para ser desenhada fora da thread de UI
    private void update() {
        boolean want = resumed && surfaceReady;
        if (want && thread == null) {
            running = true;
            thread = new Thread(this::loop, "game");
            thread.setPriority(Thread.MAX_PRIORITY);
            thread.start();
        } else if (!want && thread != null) {
            running = false;
            boolean interrupted = false;
            while (true) try { thread.join(); break; } catch (InterruptedException e) { interrupted = true; }
            if (interrupted) Thread.currentThread().interrupt();
            thread = null;
        }
    }

    // --- laco do jogo ---
    private void loop() {
        AudioTrack audio = openAudio();
        int target = Core.SAMPLES * 4;          // ~67 ms de folga no som
        long written = 0;
        if (audio != null) {
            written = Math.max(0, audio.write(new short[target], 0, target, AudioTrack.WRITE_NON_BLOCKING));
            audio.play();
        }
        double period = 1e9 / Core.FPS, next = System.nanoTime();
        while (running) {
            int steps = 0;
            while (System.nanoTime() >= next && steps < 4) {
                synchronized (LOCK) { Core.frame(touchKeys | padKeys, rgba, pcm); }
                steps++;
                double pace = 1;
                if (audio != null) {
                    int n = audio.write(pcm, 0, pcm.length, AudioTrack.WRITE_NON_BLOCKING);
                    if (n > 0) written += n;
                    // o relogio do som manda: acelera ou atrasa 0,5% para nao faltar nem sobrar
                    long queued = written - (audio.getPlaybackHeadPosition() & 0xFFFFFFFFL);
                    if (queued > target + Core.SAMPLES) pace = 1.005;
                    else if (queued < target - Core.SAMPLES) pace = .995;
                }
                next += period * pace;
            }
            if (steps == 4 && System.nanoTime() > next) next = System.nanoTime();      // atrasou demais
            if (steps > 0) present();
            long wait = (long) (next - System.nanoTime());
            if (wait > 0) try { Thread.sleep(wait / 1000000, (int) (wait % 1000000)); } catch (InterruptedException e) { return; }
        }
        if (audio != null) { audio.pause(); audio.flush(); audio.release(); }
    }

    private static AudioTrack openAudio() {
        try {
            int min = AudioTrack.getMinBufferSize(Core.RATE, AudioFormat.CHANNEL_OUT_MONO, AudioFormat.ENCODING_PCM_16BIT);
            AudioTrack t = new AudioTrack.Builder()
                    .setAudioAttributes(new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_GAME)
                            .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION).build())
                    .setAudioFormat(new AudioFormat.Builder().setSampleRate(Core.RATE)
                            .setEncoding(AudioFormat.ENCODING_PCM_16BIT).setChannelMask(AudioFormat.CHANNEL_OUT_MONO).build())
                    .setBufferSizeInBytes(Math.max(min, Core.SAMPLES * 2 * 8)).build();
            if (t.getState() == AudioTrack.STATE_INITIALIZED) return t;
            t.release();
        } catch (RuntimeException e) {
            android.util.Log.w("LillyFlip", "sem som", e);
        }
        return null;
    }

    private void present() {
        rgba.rewind();
        screen.copyPixelsFromBuffer(rgba);
        SurfaceHolder holder = getHolder();
        Canvas c = android.os.Build.VERSION.SDK_INT >= 26 ? holder.lockHardwareCanvas() : holder.lockCanvas();
        if (c == null) return;
        try {
            c.drawColor(Color.rgb(8, 16, 24));
            synchronized (layout) {
                rect.set(layout.gameX, layout.gameY, layout.gameX + layout.gameW, layout.gameY + layout.gameH);
                c.drawBitmap(screen, null, rect, pixels);
                if (!hidePad) for (Layout.Button b : layout.all) drawButton(c, b);
            }
        } finally {
            holder.unlockCanvasAndPost(c);
        }
    }

    private void drawButton(Canvas c, Layout.Button b) {
        boolean on = (touchKeys & b.key) != 0;
        rect.set(b.x - b.w / 2 + 3, b.y - b.h / 2 + 3, b.x + b.w / 2 - 3, b.y + b.h / 2 - 3);
        float radius = b.round ? b.w / 2 : Math.min(b.w, b.h) * .22f;
        shape.setColor(on ? 0xB07CC850 : 0x50A0C8A0);
        c.drawRoundRect(rect, radius, radius, shape);
        label.setColor(on ? 0xFFFFFFFF : 0xC0FFFFFF);
        boolean arrow = b.key >= Core.RIGHT && b.key <= Core.DOWN;
        if (arrow) {
            float s = b.w * .2f;
            int turn = b.key == Core.RIGHT ? 0 : b.key == Core.DOWN ? 90 : b.key == Core.LEFT ? 180 : 270;
            c.save();
            c.rotate(turn, b.x, b.y);
            shape.setColor(label.getColor());
            arrowPath.rewind();
            arrowPath.moveTo(b.x + s, b.y); arrowPath.lineTo(b.x - s * .7f, b.y - s); arrowPath.lineTo(b.x - s * .7f, b.y + s);
            arrowPath.close();
            c.drawPath(arrowPath, shape);
            c.restore();
        } else {
            label.setTextSize(b.round ? b.h * .42f : Math.min(b.h * .42f, b.w / b.label.length() * 1.35f));
            c.drawText(b.label, b.x, b.y - (label.ascent() + label.descent()) / 2, label);
        }
    }
    private final android.graphics.Path arrowPath = new android.graphics.Path();

    // --- toque e controle ---
    @Override public boolean onTouchEvent(MotionEvent e) {
        int action = e.getActionMasked(), keys = 0;
        hidePad = false;
        if (action != MotionEvent.ACTION_UP && action != MotionEvent.ACTION_CANCEL) {
            synchronized (layout) {
                for (int i = 0; i < e.getPointerCount(); i++) {
                    if (action == MotionEvent.ACTION_POINTER_UP && i == e.getActionIndex()) continue;
                    keys |= layout.keysAt(e.getX(i), e.getY(i));
                }
            }
        }
        touchKeys = keys;
        return true;
    }

    /** Controle ou teclado em uso: os botoes da tela somem ate o proximo toque. */
    void setPadKeys(int keys) { padKeys = keys; if (keys != 0) hidePad = true; }
}
