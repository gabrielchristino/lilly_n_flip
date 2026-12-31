package com.paoebyte.lillyflip;

import android.annotation.SuppressLint;
import android.content.ActivityNotFoundException;
import android.content.Context;
import android.content.Intent;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.media.AudioAttributes;
import android.media.AudioFormat;
import android.media.AudioTrack;
import android.net.Uri;
import android.view.HapticFeedbackConstants;
import android.view.MotionEvent;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.widget.Toast;
import java.io.File;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;

final class GameView extends SurfaceView implements SurfaceHolder.Callback {
    private static final String PRIVACY_URL = "https://gabrielchristino.github.io/lilly_n_flip/privacy.html";
    private static boolean started;             // o nucleo em C e unico no processo
    private static final Object LOCK = new Object();

    private final Layout layout = new Layout();
    private final ByteBuffer rgba = ByteBuffer.allocateDirect(Core.MAX_W * Core.H * 4).order(ByteOrder.nativeOrder());
    private Bitmap screen = Bitmap.createBitmap(Core.W, Core.H, Bitmap.Config.ARGB_8888);     // so a thread do jogo usa
    private final short[] pcm = new short[Core.SAMPLES];
    private final Paint pixels = new Paint(), shape = new Paint(Paint.ANTI_ALIAS_FLAG), label = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF rect = new RectF();
    private volatile int touchKeys, padKeys, ui = Core.UI_MENU;
    private int latched;                        // toque curto: vale pelo menos um quadro (LOCK)
    private volatile boolean running, hidePad, portuguese;
    private boolean surfaceReady, resumed;
    private int insetL, insetT, insetR, insetB;
    private Thread thread;

    GameView(Context context) {
        super(context);
        synchronized (LOCK) {
            if (!started) { Core.init(new File(context.getFilesDir(), "lilly_flip.sav").getPath()); started = true; }
            Core.language("pt".equals(context.getResources().getConfiguration().getLocales().get(0).getLanguage()));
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

    // --- amigos: Social fala com o Play Games, o jogo desenha ---
    private Social social;
    void connect(Social s) { social = s; }
    int best(int mode) { synchronized (LOCK) { return Core.best(mode); } }
    boolean portuguese() { synchronized (LOCK) { return Core.portuguese(); } }
    void invited() { synchronized (LOCK) { Core.invited(); } }
    void friends(int status) { synchronized (LOCK) { Core.status(status); } }
    void friends(int mode, String[] names, int[] scores, String passed) {
        synchronized (LOCK) { Core.friends(mode, names, scores, passed); }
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
            layout.compute(w, h, insetL, insetT, w - insetR, h - insetB, getResources().getDisplayMetrics().density);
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
                int columns, events;
                synchronized (layout) { columns = layout.columns; }
                if (columns != screen.getWidth()) screen = Bitmap.createBitmap(columns, Core.H, Bitmap.Config.ARGB_8888);
                synchronized (LOCK) { Core.width(columns); Core.frame(touchKeys | padKeys | latched, rgba, pcm); latched = 0; ui = Core.ui(); events = Core.event(); portuguese = Core.portuguese(); }
                if (events != 0) post(() -> { if (social != null) social.handle(events); });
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
            c.drawColor(Color.BLACK);
            synchronized (layout) {
                shape.setStyle(Paint.Style.FILL);
                shape.setColor(screen.getPixel(0, 0));              // tela mais alta que o jogo: o ceu continua
                c.drawRect(0, 0, getWidth(), layout.gameY + 1, shape);
                rect.set(layout.viewX, layout.gameY, layout.viewX + layout.viewW, layout.gameY + layout.gameH);
                c.drawBitmap(screen, null, rect, pixels);
                if (!hidePad) for (Layout.Button b : layout.buttons(ui)) drawButton(c, b);
            }
        } finally {
            holder.unlockCanvasAndPost(c);
        }
    }

    private void drawButton(Canvas c, Layout.Button b) {
        boolean on = (touchKeys & b.key) == b.key;
        float grow = on ? .94f : 1, s = Math.min(b.w, b.h);
        rect.set(b.x - b.w / 2 * grow, b.y - b.h / 2 * grow, b.x + b.w / 2 * grow, b.y + b.h / 2 * grow);
        float radius = b.round ? s / 2 : s * .25f;
        shape.setStyle(Paint.Style.FILL);
        shape.setColor(on ? 0xC07CC850 : 0x70102818);
        c.drawRoundRect(rect, radius, radius, shape);
        shape.setStyle(Paint.Style.STROKE);
        shape.setStrokeWidth(s * .035f);
        shape.setColor(on ? 0xFFFFFFFF : 0xB07CC850);
        c.drawRoundRect(rect, radius, radius, shape);
        shape.setStyle(Paint.Style.FILL);
        shape.setColor(0xE0FFFFFF);
        label.setColor(0xF0FFFFFF);
        if (b == layout.left || b == layout.right) triangle(c, b.x, b.y, s * .24f, b == layout.left ? 180 : 0);
        else if (b == layout.pause) {
            c.drawRect(b.x - s * .2f, b.y - s * .22f, b.x - s * .06f, b.y + s * .22f, shape);
            c.drawRect(b.x + s * .06f, b.y - s * .22f, b.x + s * .2f, b.y + s * .22f, shape);
        } else caption(c, b, 0, b.round ? s * .2f : s * .36f);
    }

    private void caption(Canvas c, Layout.Button b, float dy, float size) {
        label.setTextSize(size);
        String s = portuguese ? b.labelPt : b.label;
        float w = label.measureText(s), max = b.w * .84f;
        if (w > max) label.setTextSize(size * max / w);
        c.drawText(s, b.x, b.y + dy - (label.ascent() + label.descent()) / 2, label);
    }

    private final Path arrow = new Path();
    private void triangle(Canvas c, float x, float y, float s, float turn) {
        arrow.rewind();
        arrow.moveTo(x + s, y); arrow.lineTo(x - s * .7f, y - s); arrow.lineTo(x - s * .7f, y + s);
        arrow.close();
        c.save(); c.rotate(turn, x, y); c.drawPath(arrow, shape); c.restore();
    }

    // --- toque e controle ---
    @SuppressLint("ClickableViewAccessibility")
    @Override public boolean onTouchEvent(MotionEvent e) {
        int action = e.getActionMasked(), now = ui, keys = 0, tapped = 0;
        boolean down = action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN;
        if (hidePad) { hidePad = false; synchronized (LOCK) { Core.touch(true); } }
        boolean playing = now == Core.UI_PLAY || now == Core.UI_TUTORIAL;
        synchronized (layout) {
            if (action != MotionEvent.ACTION_UP && action != MotionEvent.ACTION_CANCEL && playing) {
                for (int i = 0; i < e.getPointerCount(); i++) {
                    if (action == MotionEvent.ACTION_POINTER_UP && i == e.getActionIndex()) continue;
                    keys |= layout.keysAt(now, e.getX(i), e.getY(i));
                }
            } else if (down) tapped = layout.keysAt(now, e.getX(e.getActionIndex()), e.getY(e.getActionIndex()));
        }
        int fresh = keys & ~touchKeys;
        boolean feel = fresh != 0 || tapped != 0;
        if (playing) synchronized (LOCK) { latched |= fresh; touchKeys = keys; }
        else {
            touchKeys = 0;
            if (tapped == Layout.BACK) back();
            else if (tapped == Layout.PRIVACY) openPrivacy();
            else if (tapped != 0) synchronized (LOCK) { latched |= tapped; }
            else if (down && now != Core.UI_PAUSED) {
                float x = e.getX(e.getActionIndex()), y = e.getY(e.getActionIndex());
                synchronized (LOCK) {
                    feel = Core.tap((int) Math.floor((x - layout.gameX) * Core.W / layout.gameW),
                            (int) Math.floor((y - layout.gameY) * Core.H / layout.gameH));
                }
            }
        }
        if (feel) performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
        return true;
    }

    /** A Play Store exige a politica tambem dentro do app. Abre no navegador. */
    private void openPrivacy() {
        try {
            getContext().startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(PRIVACY_URL)));
        } catch (ActivityNotFoundException e) {
            Toast.makeText(getContext(), PRIVACY_URL, Toast.LENGTH_LONG).show();
        }
    }

    /** Controle ou teclado em uso: os botoes da tela somem ate o proximo toque. */
    void setPadKeys(int keys) {
        padKeys = keys;
        if (keys != 0 && !hidePad) { hidePad = true; synchronized (LOCK) { Core.touch(false); } }
    }
}
