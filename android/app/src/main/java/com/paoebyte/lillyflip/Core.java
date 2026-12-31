package com.paoebyte.lillyflip;

import java.nio.ByteBuffer;

/** Codigo C do jogo. Chamar sempre com o lock de {@link GameView}. */
final class Core {
    static final int W = 240, MAX_W = 440, H = 160, RATE = 18157, SAMPLES = 304;
    static final double FPS = 16777216.0 / 280896.0;
    static final int A = 1, B = 2, SELECT = 4, START = 8, RIGHT = 16, LEFT = 32, UP = 64, DOWN = 128, R = 256, L = 512;

    static { System.loadLibrary("lillyflip"); }

    static native void init(String savePath);
    static native void frame(int keys, ByteBuffer rgba, short[] pcm);
    static final int UI_TAP = 0, UI_MENU = 1, UI_PLAY = 2, UI_TUTORIAL = 3, UI_PAUSED = 4, UI_ABOUT = 5;

    /** Colunas visiveis: 240 do jogo no centro, o resto e lagoa. */
    static native void width(int w);
    static native int ui();
    /** Idioma do celular; o jogador pode trocar no menu, e portuguese() diz o que vale. */
    static native void language(boolean portuguese);
    static native boolean portuguese();
    static native void touch(boolean on);
    static native boolean tap(int x, int y);
    static native void pause();

    // Ranking de amigos: ver port.h
    static final int FRIENDS_OFF = 0, FRIENDS_BUSY = 1, FRIENDS_SIGNED_OUT = 2, FRIENDS_CONSENT = 3, FRIENDS_READY = 4, FRIENDS_ERROR = 5;
    static final int EV_ON = 1, EV_OFF = 2, EV_SIGN_IN = 4, EV_CONSENT = 8, EV_INVITE = 16, EV_RANKING = 32, EV_REFRESH = 64, EV_ADD = 128, EV_BEST = 256, EV_RANKING_STAGES = 512;
    static final int STAGES = 0, ENDLESS = 1;
    static native void status(int status);
    static native void friends(int mode, String[] names, int[] scores, String passed);
    static native int event();
    static native int best(int mode);
    static native void invited();
    static native boolean back();

    private Core() { }
}
