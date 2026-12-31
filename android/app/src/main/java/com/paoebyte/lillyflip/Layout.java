package com.paoebyte.lillyflip;

/**
 * Encaixa o jogo e os botoes em qualquer tela: celular, tablet, dobravel ou janela dividida.
 * O jogo (240x160) fica no centro e a lagoa continua dos lados ate preencher a largura.
 * Nao olha modelo nem orientacao, so o espaco util e a densidade. Sem classes do Android, para testar no PC.
 */
final class Layout {
    static final int A = 1, SELECT = 4, START = 8, RIGHT = 16, LEFT = 32, BACK = 1 << 12, PRIVACY = 1 << 13;
    static final int UI_TAP = 0, UI_MENU = 1, UI_PLAY = 2, UI_TUTORIAL = 3, UI_PAUSED = 4, UI_ABOUT = 5;
    private static final float HUD = 19f / 160;     // faixa do placar, embaixo da tela do jogo

    static final class Button {
        final int key;
        final String label, labelPt;
        final boolean round;
        float x, y, w, h;                           // centro e tamanho

        Button(int key, String label, String labelPt, boolean round) { this.key = key; this.label = label; this.labelPt = labelPt; this.round = round; }

        void set(float x, float y, float w, float h) { this.x = x; this.y = y; this.w = w; this.h = h; }

        boolean near(float px, float py, float slack) {
            return Math.abs(px - x) <= w / 2 + slack && Math.abs(py - y) <= h / 2 + slack;
        }
    }

    final Button left = new Button(LEFT, "", "", true), right = new Button(RIGHT, "", "", true);
    final Button tongue = new Button(A, "TONGUE", "LÍNGUA", true);
    final Button pause = new Button(START, "", "", false), skip = new Button(SELECT, "SKIP", "AVANÇAR", false);
    final Button play = new Button(START, "PLAY", "JOGAR", true);
    final Button resume = new Button(START, "RESUME", "CONTINUAR", false), quit = new Button(BACK, "MENU", "MENU", false);
    final Button home = new Button(BACK, "MENU", "MENU", false), privacy = new Button(PRIVACY, "PRIVACY POLICY", "PRIVACIDADE", false);
    private final Button[][] shown = { {}, { play }, { left, right, tongue, pause },
            { left, right, tongue, pause, skip }, { resume, quit }, { home, privacy } };
    float gameX, gameY, gameW, gameH;               // parte central, onde se joga
    float viewX, viewW;                             // tudo o que e desenhado
    int columns = 240;                              // viewW em pixels do jogo
    boolean below;                                  // botoes embaixo do jogo, sem cobrir nada
    private float dp;

    Button[] buttons(int ui) { return shown[ui]; }

    /** Tela inteira (sw x sh) para o cenario; x0..y1 = area sem o recorte da camera, para os botoes; dp = densidade. */
    void compute(float sw, float sh, float x0, float y0, float x1, float y1, float dp) {
        this.dp = dp;
        float w = Math.max(1, x1 - x0), h = Math.max(1, y1 - y0), m = 8 * dp;
        // Polegar: proporcional a tela, mas nunca pequeno nem gigante, e sempre cabem 4 lado a lado.
        float u = Math.min(clamp(Math.min(w, h) * .19f, 60 * dp, 104 * dp), (w - 4 * m) / 4.2f);
        u = Math.min(u, h * .3f);
        float panel = 2.1f * u + 2 * m;

        // Usa os botoes embaixo se o jogo perder no maximo 12% do tamanho; senao, por cima dele.
        float over = fit(sw, sh), under = fit(sw, sh - panel);
        below = under >= over * .88f;
        float scale = below ? under : over;
        gameW = 240 * scale; gameH = 160 * scale;
        gameX = (sw - gameW) / 2;
        gameY = ((below ? sh - panel : sh) - gameH) / 2;
        int extra = (int) Math.ceil(Math.max(0, gameX / scale - .01f));
        columns = Math.min(240 + 2 * extra, 440);
        viewW = columns * scale; viewX = (sw - viewW) / 2;

        float side = 44 * dp, bottom = y1 - m;
        if (!below && gameX < x0 + 2.2f * u + m) bottom = Math.min(bottom, gameY + gameH * (1 - HUD) - m / 2);  // nao cobre as vidas
        float cy = bottom - u / 2;
        if (below) cy = Math.min(cy, gameY + gameH + panel * .62f + (sh - panel - gameH) * .25f);
        left.set(x0 + m + u / 2, cy, u, u);
        right.set(left.x + u * 1.12f, cy, u, u);
        float big = u * 1.45f;
        tongue.set(x1 - m - big / 2, cy + u / 2 - big / 2, big, big);
        pause.set(x1 - m - side / 2, y0 + m + side / 2, side, side);
        skip.set(x0 + m + side * .8f, y0 + m + side / 2, side * 1.6f, side);
        play.set(tongue.x, tongue.y, big, big);
        if (!below && gameX + gameW * .975f > play.x - play.w / 2) {        // cobriria os recordes: vai para cima da lua
            float d = Math.min(play.w, gameH * .19f);
            play.set(gameX + gameW * .86f, gameY + gameH * .1f, d, d);
        }

        float cx = gameX + gameW / 2, bh = Math.max(48 * dp, gameH * .16f), bw = Math.min(bh * 3.2f, gameW * .42f);
        resume.set(cx - bw * .54f, gameY + gameH * .5f, bw, bh);
        quit.set(cx + bw * .54f, gameY + gameH * .5f, bw, bh);
        float ay = gameY + gameH * 144.5f / 160, ah = gameH * 16 / 160;      // rodape da moldura do ABOUT
        home.set(gameX + gameW * 58 / 240, ay, gameW * 72 / 240, ah);
        privacy.set(gameX + gameW * 158 / 240, ay, gameW * 112 / 240, ah);
    }

    private static float fit(float w, float h) {
        return Math.max(.1f, Math.min(w / 240, h / 160));
    }

    private static float clamp(float v, float lo, float hi) { return Math.max(lo, Math.min(v, hi)); }

    /**
     * Teclas sob um dedo. Na partida nao e preciso acertar o desenho: cada metade da tela vai
     * para o botao mais perto, entao da para deslizar o polegar de um lado para o outro.
     */
    int keysAt(int ui, float x, float y) {
        boolean game = ui == UI_PLAY || ui == UI_TUTORIAL;
        for (Button b : shown[ui]) {
            boolean small = !game || b == pause || b == skip;
            if (small && b.near(x, y, 6 * dp)) return b.key;
        }
        if (!game) return 0;
        if (x > (right.x + right.w / 2 + tongue.x - tongue.w / 2) / 2) return tongue.key;
        return x < (left.x + right.x) / 2 ? LEFT : RIGHT;
    }
}
