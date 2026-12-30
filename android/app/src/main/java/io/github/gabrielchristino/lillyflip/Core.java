package io.github.gabrielchristino.lillyflip;

import java.nio.ByteBuffer;

/** Codigo C do jogo. Chamar sempre com o lock de {@link GameView}. */
final class Core {
    static final int W = 240, H = 160, RATE = 18157, SAMPLES = 304;
    static final double FPS = 16777216.0 / 280896.0;
    static final int A = 1, B = 2, SELECT = 4, START = 8, RIGHT = 16, LEFT = 32, UP = 64, DOWN = 128, R = 256, L = 512;

    static { System.loadLibrary("lillyflip"); }

    static native void init(String savePath);
    static native void frame(int keys, ByteBuffer rgba, short[] pcm);
    static native void pause();
    static native boolean back();

    private Core() { }
}
