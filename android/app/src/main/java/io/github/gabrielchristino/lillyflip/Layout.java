package io.github.gabrielchristino.lillyflip;

/** Posicao da tela do jogo e dos botoes. Sem classes do Android, para testar no PC. */
final class Layout {
    static final class Button {
        final int key;
        final String label;
        final boolean round;
        float x, y, w, h;                       // centro e tamanho

        Button(int key, String label, boolean round) { this.key = key; this.label = label; this.round = round; }

        void set(float x, float y, float w, float h) { this.x = x; this.y = y; this.w = w; this.h = h; }
    }

    static final int LEFT = 32, RIGHT = 16, UP = 64, DOWN = 128;
    final Button left = new Button(LEFT, "<", false), right = new Button(RIGHT, ">", false);
    final Button up = new Button(UP, "^", false), down = new Button(DOWN, "v", false);
    final Button a = new Button(1, "A", true), b = new Button(2, "B", true);
    final Button select = new Button(4, "SELECT", false), start = new Button(8, "START", false);
    final Button l = new Button(512, "L", false), r = new Button(256, "R", false);
    final Button[] all = { left, right, up, down, a, b, select, start, l, r };
    float gameX, gameY, gameW, gameH;

    /** Area util (sem recorte da camera) em pixels; dp = densidade da tela. */
    void compute(float x0, float y0, float x1, float y1, float dp) {
        float w = x1 - x0, h = y1 - y0;
        boolean wide = w >= h;
        float u;                                // unidade: lado de uma seta
        if (wide) {
            float scale = scale(w, h);
            gameW = 240 * scale; gameH = 160 * scale;
            gameX = x0 + (w - gameW) / 2; gameY = y0 + (h - gameH) / 2;
            float small = clamp(h * .13f, 46 * dp, 84 * dp);     // maior em tablet
            u = clamp((w - gameW) / 2 / 3.1f, small, Math.max(small, 64 * dp));
        } else {
            float scale = scale(w, h * .55f);
            gameW = 240 * scale; gameH = 160 * scale;
            gameX = x0 + (w - gameW) / 2; gameY = y0 + Math.max(0, (h * .5f - gameH) / 2);
            u = clamp(w / 6.6f, 44 * dp, 84 * dp);
        }
        float m = 6 * dp, padX = x0 + m + 1.5f * u, padY = y1 - m - 1.5f * u - (wide ? h * .06f : h * .08f);
        left.set(padX - u, padY, u, u);
        right.set(padX + u, padY, u, u);
        up.set(padX, padY - u, u, u);
        down.set(padX, padY + u, u, u);
        float big = u * 1.45f, small = u * 1.1f;
        a.set(x1 - m - big / 2, padY - u * .45f, big, big);
        b.set(x1 - m - big - small * .42f, padY + u * .8f, small, small);
        float sw = Math.max(64 * dp, u * 1.35f), sh = 34 * dp, lw = 40 * dp;
        float top = wide ? y0 + m + sh / 2 : padY - u * 3.2f;
        select.set(x0 + m + sw / 2, top, sw, sh);
        start.set(x1 - m - sw / 2, top, sw, sh);
        l.set(x0 + m + lw / 2, top + sh + m, lw, sh);
        r.set(x1 - m - lw / 2, top + sh + m, lw, sh);
    }

    private static float scale(float w, float h) {
        float s = Math.min(w / 240, h / 160);
        return s >= 3 ? (float) Math.floor(s) : s;      // inteiro: pixels todos iguais
    }

    private static float clamp(float v, float lo, float hi) { return Math.max(Math.min(v, hi), Math.min(lo, hi)); }

    /** Teclas sob um dedo. O direcional aceita deslizar e diagonais (cima + lado). */
    int keysAt(float x, float y) {
        float u = left.w, dx = x - up.x, dy = y - left.y;
        if (Math.abs(dx) < u * 1.8f && Math.abs(dy) < u * 1.8f) {
            if (Math.abs(dx) < u * .3f && Math.abs(dy) < u * .3f) return 0;
            int k = 0;
            if (dx < -u * .3f && Math.abs(dy) < -dx * 2.4f) k |= LEFT;
            if (dx > u * .3f && Math.abs(dy) < dx * 2.4f) k |= RIGHT;
            if (dy < -u * .3f && Math.abs(dx) < -dy * 2.4f) k |= UP;
            if (dy > u * .3f && Math.abs(dx) < dy * 2.4f) k |= DOWN;
            return k;
        }
        Button best = null;
        float bestD = Float.MAX_VALUE;
        for (int i = 4; i < all.length; i++) {
            Button t = all[i];
            float slack = t.round ? 1.3f : 1.15f;
            float ex = Math.abs(x - t.x) / (t.w / 2 * slack), ey = Math.abs(y - t.y) / (t.h / 2 * slack);
            float d = t.round ? ex * ex + ey * ey : Math.max(ex, ey);
            if (d <= 1 && d < bestD) { best = t; bestD = d; }
        }
        return best == null ? 0 : best.key;
    }
}
