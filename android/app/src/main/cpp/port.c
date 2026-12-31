/* Faz o papel do hardware do GBA para o codigo de gba/: paleta, SRAM, teclas,
   DMA, Direct Sound, escurecimento e tremida da tela. A logica e a mesma. */
#include <stdio.h>
#include <string.h>
#include "port.h"
#include "../../../../../gba/gba.h"

static u16 port_pal[256];
static u8 port_sram[1024];
static u16 port_page[1];                     /* so identifica a tela; os pixels ficam em view */
static u8 view[3][SCREEN_H * PORT_MAX_W];    /* tela, fundo do menu, fundo da partida */
static int margin;                           /* colunas a mais de cada lado */
#define EDGE (margin * 4 / 3)
static void port_scenery(int stars);
static void draw_language(int c);
static int port_menu_bar(int pulse);
static int port_keys;
#define PAL port_pal
#define SRAM port_sram
#define KEYINPUT (~port_keys)
static u8 *surface(const void *page);
static void dma_copy(void *dst, const void *src, int words) {
    memcpy(surface(dst), surface(src), words * 4 / SCREEN_W * PORT_MAX_W);
}

#include "lang.c"

/* Textos da versao de GBA trocados quando se joga por toque. */
static int touch_mode = 1;
static const char *label(const char *s) {
    static const char *const swap[][2] = {
        { "PRESS RIGHT TO JUMP", "TAP > TO JUMP RIGHT" }, { "NOW JUMP LEFT TO BALANCE", "NOW TAP < TO BALANCE" },
        { "PRESS A TO CATCH THE FLY", "TAP TONGUE TO CATCH THE FLY" }, { "HOLD UP + A TO AIM UP", "TAP TONGUE TO CATCH THE FLY" },
        { "SELECT: SKIP TUTORIAL", "TAP SKIP TO END THE TUTORIAL" }, { "L:SOUND", "SOUND" }, { "R:MUSIC", "MUSIC" },
        { "SELECT:CHALLENGES", "CHALLENGES" }, { "B:HAT", "HAT" }, { "PRESS A", "TAP TO CONTINUE" },
        { "A:CHOOSE  B:ERASE", "TAP THE LETTERS" }, { "START:TUTORIAL  SELECT:ABOUT", "TUTORIAL            ABOUT" },
        { "PRESS ANY BUTTON", "" } };
    if (touch_mode) for (unsigned i = 0; i < sizeof swap / sizeof *swap; i++) if (!strcmp(s, swap[i][0])) return translate(swap[i][1]);
    return translate(s);
}
#define text(x, y, s, c) text(x, y, label(s), c)
#define text_center(y, s, c) text_center(y, label(s), c)
#define text_width(s) text_width(label(s))

#include "../../../../../gba/main.c"

/* --- desenho: como video.c, mas em 8 bits e com margens laterais --- */
#define VIEW_W (SCREEN_W + 2 * margin)
static u8 *surface(const void *page) { return view[page == background ? 1 : page == background_game ? 2 : 0]; }
static u8 *row_at(int y) { return surface(draw_page) + y * PORT_MAX_W + margin; }     /* x = 0 do jogo */

void pixel(int x, int y, int c) {
    if (x >= -margin && x < SCREEN_W + margin && (unsigned)y < (unsigned)clip_bottom) row_at(y)[x] = c;
}
void fill(int x0, int y0, int x1, int y1, int c) {
    if (x0 <= 0 && x1 >= SCREEN_W) { x0 = -margin; x1 = SCREEN_W + margin; }          /* faixas inteiras: ceu, agua, placar */
    if (x0 < -margin) x0 = -margin;
    if (x1 > SCREEN_W + margin) x1 = SCREEN_W + margin;
    if (y0 < 0) y0 = 0;
    if (y1 > clip_bottom) y1 = clip_bottom;
    if (x0 < x1) for (int y = y0; y < y1; y++) memset(row_at(y) + x0, c, x1 - x0);
}
void line(int x0, int y0, int x1, int y1, int c) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        pixel(x0, y0, c);
        if (x0 == x1 && y0 == y1) return;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}
void polygon(const int *vx, const int *vy, int n, int c) {
    int left[SCREEN_H], right[SCREEN_H], top = vy[0], bottom = vy[0];
    for (int i = 1; i < n; i++) {
        if (vy[i] < top) top = vy[i];
        if (vy[i] > bottom) bottom = vy[i];
    }
    if (top < 0) top = 0;
    if (bottom >= clip_bottom) bottom = clip_bottom - 1;
    for (int y = top; y <= bottom; y++) { left[y] = 0x7FFF; right[y] = -0x7FFF; }
    for (int i = 0; i < n; i++) {
        int j = i + 1 == n ? 0 : i + 1, x1 = vx[i], y1 = vy[i], x2 = vx[j], y2 = vy[j];
        if (y1 > y2) { int t = x1; x1 = x2; x2 = t; t = y1; y1 = y2; y2 = t; }
        int h = y2 - y1;
        if (h >= 512) continue;
        if (h == 0) {
            if (y1 < top || y1 > bottom) continue;
            int a = x1 < x2 ? x1 : x2, b = x1 < x2 ? x2 : x1;
            if (a < left[y1]) left[y1] = a;
            if (b > right[y1]) right[y1] = b;
            continue;
        }
        int step = (x2 - x1) * (int)reciprocal[h], x = x1 * 65536 + 0x8000;
        if (y1 < top) { x += step * (top - y1); y1 = top; }
        if (y2 > bottom) y2 = bottom;
        for (int y = y1; y <= y2; y++, x += step) {
            int px = x >> 16;
            if (px < left[y]) left[y] = px;
            if (px > right[y]) right[y] = px;
        }
    }
    for (int y = top; y <= bottom; y++) {
        int l = left[y] < -margin ? -margin : left[y], r = right[y] >= SCREEN_W + margin ? SCREEN_W + margin - 1 : right[y];
        if (l <= r) memset(row_at(y) + l, c, r - l + 1);
    }
}

/* Continua a lagoa dos lados com as plantas do proprio cenario. x' = at + x * flip */
static void plants(int first, int last, int at, int flip) {
    for (int i = first; i <= last; i++) {
        const RenderShape *p = &background_plants[i];
        int x[8];
        for (int k = 0; k < p->vertex_count; k++) x[k] = at + p->vertex_x[k] * flip;
        poly_w(x, p->vertex_y, p->vertex_count, p->color);
    }
}
static void port_scenery(int stars) {
    enum { REEDS = 0, REEDS_END = 11, BUSH_L = 12, BUSH_L_END = 21, BUSH_R = 22, BUSH_R_END = 27, REFLEX = 28, REFLEX_END = 31 };
    int e = EDGE;
    if (!e) return;
    for (int side = -1; side <= 1; side += 2) for (int i = 0; i < 5; i++) {      /* reflexos na agua */
        static const u8 dx[5] = { 22, 60, 36, 84, 108 }, y[5] = { 84, 98, 118, 134, 160 }, w[5] = { 30, 42, 50, 36, 60 };
        int x = side < 0 ? -dx[i] : 320 + dx[i];
        line_w(x - w[i] / 2, y[i], x + w[i] / 2, y[i] - 1, 241);
    }
    if (stars) for (int i = 0; i < 12; i++) {
        int x = 8 + i / 2 * 21, y = 9 + i * 29 % 57;
        pixel(W(i & 1 ? -x : 320 + x), W(y), 1);
    }
    plants(BUSH_L, BUSH_L_END, -1, -1);                 /* completa as moitas que o GBA cortava na borda */
    plants(BUSH_R, BUSH_R_END, 639, -1);
    if (e >= 40) {
        plants(REFLEX, REFLEX_END, 320 + e - 4, -1); plants(REEDS, REEDS_END, 320 + e - 4, -1);
        draw_small_pad(-e * 55 / 100, 118);
        draw_small_pad(320 + e * 45 / 100, 150);
    }
    if (e >= 50) { plants(BUSH_L, BUSH_L_END, -e, 1); plants(BUSH_R, BUSH_R_END, e, 1); }
}

void port_width(int w) {
    int m = (w - SCREEN_W) / 2;
    if (m < 0) m = 0;
    if (m > (PORT_MAX_W - SCREEN_W) / 2) m = (PORT_MAX_W - SCREEN_W) / 2;
    if (m == margin) return;
    margin = m;
    build_menu_background(); build_game_background(look);
}

#include "friends.c"

/* --- som: canal A = banjo, B = efeitos --- */
#define NOTE_LENGTH (304 * 42)               /* tamanho de cada nota em gen.py */
static struct { const s8 *p; int left; } channel[2];
static void start(int dma, u32 fifo, const s8 *p) {
    (void)fifo;
    int b = dma == 0xC8;
    channel[b].p = p;
    channel[b].left = b ? 1 << 30 : NOTE_LENGTH;   /* B e parado por b_frames */
}
static void stop(int dma, u32 fifo, u16 reset) { (void)fifo; (void)reset; channel[dma == 0xC8].p = 0; }
#include "../../../../../gba/audio.c"

static void mix(short *pcm) {
    for (int i = 0; i < PORT_SAMPLES; i++) {
        int v = 0;
        for (int c = 0; c < 2; c++) if (channel[c].p) {
            v += *channel[c].p++;
            if (--channel[c].left == 0) channel[c].p = 0;
        }
        v *= 128;
        pcm[i] = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
    }
}

/* --- save em arquivo, gravado so quando muda --- */
static char save_file[1024];
static u8 saved[sizeof port_sram];
static void flush_save(void) {
    if (!save_file[0] || !memcmp(saved, port_sram, sizeof saved)) return;
    memcpy(saved, port_sram, sizeof saved);
    char tmp[1040];
    snprintf(tmp, sizeof tmp, "%s.tmp", save_file);
    FILE *f = fopen(tmp, "wb");
    if (!f) return;
    int ok = fwrite(saved, sizeof saved, 1, f) == 1;
    ok &= fclose(f) == 0;
    if (ok) rename(tmp, save_file); else remove(tmp);
}

void port_init(const char *path) {
    _Static_assert(sizeof(SaveData) + 5 <= sizeof port_sram, "save nao cabe");
    memset(port_sram, 0xFF, sizeof port_sram);
    snprintf(save_file, sizeof save_file, "%s", path ? path : "");
    FILE *f = save_file[0] ? fopen(save_file, "rb") : 0;
    if (f) {
        if (fread(port_sram, sizeof port_sram, 1, f) != 1) memset(port_sram, 0xFF, sizeof port_sram);
        fclose(f);
    }
    memcpy(saved, port_sram, sizeof saved);
    memcpy(port_pal, game_palette, sizeof port_pal);
    set_look(LOOK_NIGHT);
    draw_page = port_page;
    load_all();
    load_stages_best();
    forced = save.pad[1] <= 2 ? save.pad[1] : 0;
    build_menu_background();
    note_index = -1; track_length = music_length;
    set_buzz(1);
    fade_state = 2; fade_level = 13;
}

void port_frame(int keys, unsigned char *rgba, short *pcm) {
    static int swallow;                 /* com o painel aberto, controle e teclado so fecham o painel */
    if (screen) { if (!swallow) swallow = 1 | keys << 1; else { if (keys & ~(swallow >> 1) & (KEY_B | KEY_START)) screen = SC_NONE; swallow = 1 | keys << 1; } }
    else if (swallow && !keys) swallow = 0;
    port_keys = swallow ? 0 : keys;
    step();
    friends_step();
    audio_vblank();
    if (!b_kind) channel[1].p = 0;      /* zumbido que acabou no quadro em que foi desligado */
    mix(pcm);
    flush_save();

    if (state == MENU && screen) draw_friends();
    else if (state == MENU) { draw_menu(); draw_language(252); }
    else if (state == PLAYING) draw_game();
    else if (state == ABOUT) draw_about();
    else if (state == CHALLENGES) draw_challenges();
    else draw_over();
    if (!screen) draw_race();

    int light = 16 - fade_level * 16 / 13, dx = 0, dy = 0;
    if (state == PLAYING && shake > 0 && !paused) { dx = rnd(6) - 3; dy = rnd(6) - 3; }
    unsigned char lut[256][3];
    for (int i = 0; i < 256; i++) for (int k = 0; k < 3; k++) {
        int v = (port_pal[i] >> (5 * k) & 31) * light / 16;
        lut[i][k] = v << 3 | v >> 2;
    }
    for (int y = 0; y < SCREEN_H; y++) for (int x = 0; x < VIEW_W; x++, rgba += 4) {
        int sx = x + dx, sy = y + dy;                   /* na tremida, a borda se repete em vez de ficar preta */
        sx = sx < 0 ? 0 : sx >= VIEW_W ? VIEW_W - 1 : sx; sy = sy < 0 ? 0 : sy >= SCREEN_H ? SCREEN_H - 1 : sy;
        int c = view[0][sy * PORT_MAX_W + sx];
        rgba[0] = lut[c][0]; rgba[1] = lut[c][1]; rgba[2] = lut[c][2]; rgba[3] = 255;
    }
}

void port_pause(void) {
    if (state == PLAYING && !paused && alive == 1) { paused = 1; set_buzz(0); }
}
int port_back(void) {
    if (state == MENU && screen) { screen = SC_NONE; return 1; }
    if (state == MENU) return 0;
    if (fade_state == 1) return 1;
    if (state == PLAYING && !paused && alive == 1) port_pause();
    else if (state != NEW_HIGH_SCORE) go(MENU);    /* nao perde o recorde sem querer */
    return 1;
}

void port_language(int pt) { system_pt = pt; }
int port_portuguese(void) { return portuguese(); }
static void switch_language(void) { forced = save.pad[1] = portuguese() ? 1 : 2; save_all(); }
static void draw_language(int c) {
    if (touch_mode) { frame(2, 12, 23, 28, c, 240); text(7, 17, portuguese() ? "PT" : "EN", c); }
}

void port_touch(int on) { touch_mode = on; }

/* Faixa de baixo do menu por toque. x[i] = inicio de cada item; HAT so aparece com algum chapeu liberado. */
enum { BAR = 5, BAR_HAT = 2, BAR_FRIENDS = 3, KEY_FRIENDS = 1 << 14 };
static const char *const bar_text[BAR] = { "SOUND", "MUSIC", "HAT", "FRIENDS", "CHALLENGES" };
static const int bar_key[BAR] = { KEY_L, KEY_R, KEY_B, KEY_FRIENDS, KEY_SELECT };
static void bar_layout(int *x) {
    int total = 0, n = 0, at = 5;
    for (int i = 0; i < BAR; i++) if (i != BAR_HAT || save.unlocked) { total += text_width(bar_text[i]); n++; }
    int gap = (SCREEN_W - 10 - total) / (n - 1);
    for (int i = 0; i < BAR; i++) {
        x[i] = at;
        if (i != BAR_HAT || save.unlocked) at += text_width(bar_text[i]) + gap;
    }
}
static int port_menu_bar(int pulse) {
    int x[BAR];
    if (!touch_mode) return 0;
    bar_layout(x);
    for (int i = 0; i < BAR; i++) if (i != BAR_HAT || save.unlocked)
        text(x[i], 151, bar_text[i], (i == 0 && sfx_paused) || (i == 1 && music_paused) ? 2 : i == BAR_FRIENDS && news_mode() >= 0 ? 251 : pulse);
    return 1;
}
static int bar_tap(int px) {                 /* o item mais perto do dedo */
    int x[BAR], best = 0, near = 999;
    bar_layout(x);
    for (int i = 0; i < BAR; i++) if (i != BAR_HAT || save.unlocked) {
        int end = x[i] + text_width(bar_text[i]), d = px < x[i] ? x[i] - px : px > end ? px - end : 0;
        if (d < near) { near = d; best = bar_key[i]; }
    }
    return best;
}
int port_ui(void) {
    if (state == MENU) return screen ? UI_TAP : UI_MENU;
    if (state == ABOUT && fade_state != 1) return UI_ABOUT;
    if (state != PLAYING) return UI_TAP;
    return paused ? UI_PAUSED : tut_step ? UI_TUTORIAL : UI_PLAY;
}
static int inside(int x, int y, int x0, int y0, int x1, int y1) { return x >= x0 && x < x1 && y >= y0 && y < y1; }
/* Areas um pouco maiores que o desenho de draw_menu, draw_over e draw_challenges. */
int port_tap(int x, int y) {
    int k = 0;
    if (fade_state == 1 || !inside(x, y, 0, 0, SCREEN_W, SCREEN_H)) return 0;
    if (state == MENU && screen) return friends_tap(x, y);
    if (state == MENU) {
        if (news_mode() >= 0 && y >= 133 && y < 148) k = KEY_FRIENDS;
        else if (y >= 142) k = bar_tap(x);
        else if (inside(x, y, 0, 4, 28, 34)) { if (!fade_state) switch_language(); return 1; }
        else if (inside(x, y, 38, 110, 150, 142)) k = KEY_RIGHT;                /* modo */
        else if (inside(x, y, 0, 44, 150, 110)) k = KEY_UP;                     /* sapo */
    } else if (state == CHALLENGES) k = y < 136 ? KEY_A : x < SCREEN_W / 2 ? KEY_START : KEY_SELECT;
    else if (state == GAME_OVER) k = KEY_A;        /* ABOUT tem botoes proprios */
    else if (state == NEW_HIGH_SCORE && ticks >= over_unlock && inside(x, y, 24, 57, 220, 133)) {
        cursor_col = (x - 24) / 28; cursor_row = (y - 57) / 19; k = KEY_A;
    }
    if (k == KEY_FRIENDS) { if (!fade_state) open_list(); }
    else if (k) press(k);
    return k != 0;
}
