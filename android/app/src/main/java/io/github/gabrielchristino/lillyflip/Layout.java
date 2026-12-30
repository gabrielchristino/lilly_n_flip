package io.github.gabrielchristino.lillyflip;

/**
 * Encaixa o jogo e os botoes em qualquer tela: celular, tablet, dobravel, janela dividida, deitado ou em pe.
 * Nao olha modelo nem orientacao, so o espaco util e a densidade. Sem classes do Android, para testar no PC.
 */
final class Layout {
    static final int A = 1, SELECT = 4, START = 8, RIGHT = 16, LEFT = 32, UP = 64, BACK = 1 << 12;
    static final int UI_TAP = 0, UI_MENU = 1, UI_PLAY = 2, UI_TUTORIAL = 3, UI_PAUSED = 4;
    private static final float HUD = 19f / 160;     // faixa do placar, embaixo da tela do jogo

    static final class Button {
        final int key;
        final String label;
        final boolean round;
        float x, y, w, h;                           // centro e tamanho

        Button(int key, String label, boolean round) { this.key = key; this.label = label; this.round = round; }

        void set(float x, float y, float w, float h) { this.x = x; this.y = y; this.w = w; this.h = h; }

        boolean near(float px, float py, float slack) {
            return Math.abs(px - x) <= w / 2 + slack && Math.abs(py - y) <= h / 2 + slack;
        }
    }

    final Button left = new Button(LEFT, "", true), right = new Button(RIGHT, "", true);
    final Button tongue = new Button(A, "TONGUE", true), aim = new Button(UP | A, "UP", true);
    final Button pause = new Button(START, "", false), skip = new Button(SELECT, "SKIP", false);
    final Button play = new Button(START, "PLAY", true);
    final Button resume = new Button(START, "RESUME", false), quit = new Button(BACK, "MENU", false);
    private final Button[][] shown = { {}, { play }, { left, right, aim, tongue, pause },
            { left, right, aim, tongue, pause, skip }, { resume, quit } };
    float gameX, gameY, gameW, gameH;
    boolean below;                                  // botoes embaixo do jogo, sem cobrir nada
    private float dp;

    Button[] buttons(int ui) { return shown[ui]; }

    /** Area util em pixels, ja sem o recorte da camera; dp = densidade. */
    void compute(float x0, float y0, float x1, float y1, float dp) {
        this.dp = dp;
        float w = Math.max(1, x1 - x0), h = Math.max(1, y1 - y0), m = 8 * dp;
        // Polegar: proporcional a tela, mas nunca pequeno nem gigante, e sempre cabem 4 lado a lado.
        float u = Math.min(clamp(Math.min(w, h) * .19f, 60 * dp, 104 * dp), (w - 4 * m) / 4.2f);
        u = Math.min(u, h * .3f);
        float panel = 2.1f * u + 2 * m;

        // Usa os botoes embaixo se o jogo perder no maximo 12% do tamanho; senao, por cima dele.
        float over = fit(w, h), under = fit(w, h - panel);
        below = under >= over * .88f;
        float scale = below ? under : over;
        gameW = 240 * scale; gameH = 160 * scale;
        gameX = x0 + (w - gameW) / 2;
        gameY = y0 + ((below ? h - panel : h) - gameH) / 2;

        float side = 44 * dp, bottom = y1 - m;
        if (!below && gameX < x0 + 2.2f * u + m) bottom = Math.min(bottom, gameY + gameH * (1 - HUD) - m / 2);  // nao cobre as vidas
        float cy = bottom - u / 2;
        if (below) cy = Math.min(cy, gameY + gameH + panel * .62f + (h - panel - gameH) * .25f);
        left.set(x0 + m + u / 2, cy, u, u);
        right.set(left.x + u * 1.12f, cy, u, u);
        tongue.set(x1 - m - u * .6f, cy - u * .1f, u * 1.2f, u * 1.2f);
        // o da mira fica em cima do outro, ou ao lado quando ha pouca altura
        if (below) aim.set(tongue.x - u * 1.15f, tongue.y - u * .1f, u * .92f, u * .92f);
        else aim.set(tongue.x, tongue.y - u * 1.15f, u * .92f, u * .92f);
        pause.set(x1 - m - side / 2, y0 + m + side / 2, side, side);
        skip.set(x0 + m + side * .8f, y0 + m + side / 2, side * 1.6f, side);
        play.set(tongue.x, tongue.y, u * 1.2f, u * 1.2f);
        if (!below && gameX + gameW > play.x - play.w / 2) play.y = Math.min(play.y, gameY + gameH * .8f - play.h / 2);

        float cx = gameX + gameW / 2, bh = Math.max(48 * dp, gameH * .16f), bw = Math.min(bh * 3.2f, gameW * .42f);
        resume.set(cx - bw * .54f, gameY + gameH * .5f, bw, bh);
        quit.set(cx + bw * .54f, gameY + gameH * .5f, bw, bh);
    }

    private static float fit(float w, float h) {
        float s = Math.max(.1f, Math.min(w / 240, h / 160)), whole = (float) Math.floor(s);
        return whole >= 2 && whole / s > .95f ? whole : s;      // quase inteiro: pixels todos iguais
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
        if (x < (right.x + right.w / 2 + aim.x - aim.w / 2) / 2) return x < (left.x + right.x) / 2 ? LEFT : RIGHT;
        return dist(aim, x, y) < dist(tongue, x, y) ? aim.key : tongue.key;
    }

    private static float dist(Button b, float x, float y) { return (float) Math.hypot(x - b.x, y - b.y) / b.w; }
}
