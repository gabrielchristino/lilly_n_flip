package io.github.gabrielchristino.lillyflip;

import java.nio.ByteBuffer;

/** Codigo C do jogo. Chamar sempre com o lock de {@link GameView}. */
final class Core {
    static final int W = 240, MAX_W = 440, H = 160, RATE = 18157, SAMPLES = 304;
    static final double FPS = 16777216.0 / 280896.0;
    static final int A = 1, B = 2, SELECT = 4, START = 8, RIGHT = 16, LEFT = 32, UP = 64, DOWN = 128, R = 256, L = 512;

    static { System.loadLibrary("lillyflip"); }

    static native void init(String savePath);
    static native void frame(int keys, ByteBuffer rgba, short[] pcm);
    static final int UI_TAP = 0, UI_MENU = 1, UI_PLAY = 2, UI_TUTORIAL = 3, UI_PAUSED = 4;

    /** Colunas visiveis: 240 do jogo no centro, o resto e lagoa. */
    static native void width(int w);
    static native int ui();
    static native void touch(boolean on);
    static native boolean tap(int x, int y);
    static native void pause();
    static native boolean back();

    private Core() { }
}
