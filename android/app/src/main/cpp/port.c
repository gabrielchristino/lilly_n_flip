/* Faz o papel do hardware do GBA para o codigo de gba/: paleta, SRAM, teclas,
   DMA, Direct Sound, escurecimento e tremida da tela. A logica e a mesma. */
#include <stdio.h>
#include <string.h>
#include "port.h"
#include "../../../../../gba/gba.h"

static u16 port_pal[256];
static u8 port_sram[1024];
static u16 port_page[SCREEN_W * SCREEN_H / 2] __attribute__((aligned(4)));
static int port_keys;
#define PAL port_pal
#define SRAM port_sram
#define KEYINPUT (~port_keys)
static void dma_copy(void *dst, const void *src, int words) { memcpy(dst, src, words * 4); }

/* Textos da versao de GBA trocados quando se joga por toque. */
static int touch_mode = 1;
static const char *label(const char *s) {
    static const char *const swap[][2] = {
        { "PRESS RIGHT TO JUMP", "TAP > TO JUMP RIGHT" }, { "NOW JUMP LEFT TO BALANCE", "NOW TAP < TO BALANCE" },
        { "PRESS A TO CATCH THE FLY", "TAP TONGUE TO CATCH THE FLY" }, { "HOLD UP + A TO AIM UP", "TAP UP TO AIM UP" },
        { "SELECT: SKIP TUTORIAL", "TAP SKIP TO SKIP TUTORIAL" }, { "L:SOUND", "SOUND" }, { "R:MUSIC", "MUSIC" },
        { "SELECT:CHALLENGES", "CHALLENGES" }, { "B:HAT", "HAT" }, { "PRESS A", "TAP TO CONTINUE" },
        { "A:CHOOSE  B:ERASE", "TAP THE LETTERS" }, { "START:TUTORIAL  SELECT:ABOUT", "TUTORIAL            ABOUT" },
        { "PRESS ANY BUTTON", "TAP TO GO BACK" } };
    if (touch_mode) for (unsigned i = 0; i < sizeof swap / sizeof *swap; i++) if (!strcmp(s, swap[i][0])) return swap[i][1];
    return s;
}
#define text(x, y, s, c) text(x, y, label(s), c)
#define text_center(y, s, c) text_center(y, label(s), c)
#define text_width(s) text_width(label(s))

#include "../../../../../gba/main.c"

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
    build_menu_background();
    note_index = -1; track_length = music_length;
    set_buzz(1);
    fade_state = 2; fade_level = 13;
}

void port_frame(int keys, unsigned char *rgba, short *pcm) {
    port_keys = keys;
    step();
    audio_vblank();
    if (!b_kind) channel[1].p = 0;      /* zumbido que acabou no quadro em que foi desligado */
    mix(pcm);
    flush_save();

    if (state == MENU) draw_menu();
    else if (state == PLAYING) draw_game();
    else if (state == ABOUT) draw_about();
    else if (state == CHALLENGES) draw_challenges();
    else draw_over();

    int light = 16 - fade_level * 16 / 13, dx = 0, dy = 0;
    if (state == PLAYING && shake > 0 && !paused) { dx = rnd(6) - 3; dy = rnd(6) - 3; }
    unsigned char lut[256][3];
    for (int i = 0; i < 256; i++) for (int k = 0; k < 3; k++) {
        int v = (port_pal[i] >> (5 * k) & 31) * light / 16;
        lut[i][k] = v << 3 | v >> 2;
    }
    const u8 *page = (const u8 *)port_page;
    for (int y = 0; y < SCREEN_H; y++) for (int x = 0; x < SCREEN_W; x++, rgba += 4) {
        int sx = x + dx, sy = y + dy;
        int c = (unsigned)sx < SCREEN_W && (unsigned)sy < SCREEN_H ? page[sy * SCREEN_W + sx] : 0;
        rgba[0] = lut[c][0]; rgba[1] = lut[c][1]; rgba[2] = lut[c][2]; rgba[3] = 255;
    }
}

void port_pause(void) {
    if (state == PLAYING && !paused && alive == 1) { paused = 1; set_buzz(0); }
}
int port_back(void) {
    if (state == MENU) return 0;
    if (fade_state == 1) return 1;
    if (state == PLAYING && !paused && alive == 1) port_pause();
    else if (state != NEW_HIGH_SCORE) go(MENU);    /* nao perde o recorde sem querer */
    return 1;
}

void port_touch(int on) { touch_mode = on; }
int port_ui(void) {
    if (state == MENU) return UI_MENU;
    if (state != PLAYING) return UI_TAP;
    return paused ? UI_PAUSED : tut_step ? UI_TUTORIAL : UI_PLAY;
}
static int inside(int x, int y, int x0, int y0, int x1, int y1) { return x >= x0 && x < x1 && y >= y0 && y < y1; }
/* Areas um pouco maiores que o desenho de draw_menu, draw_over e draw_challenges. */
int port_tap(int x, int y) {
    int k = 0;
    if (fade_state == 1 || !inside(x, y, 0, 0, SCREEN_W, SCREEN_H)) return 0;
    if (state == MENU) {
        if (y >= 142) k = x < 50 ? KEY_L : x < 112 ? KEY_R : KEY_SELECT;
        else if (save.unlocked && inside(x, y, 0, 128, 38, 142)) k = KEY_B;
        else if (inside(x, y, 38, 110, 150, 142)) k = KEY_RIGHT;                /* modo */
        else if (inside(x, y, 0, 44, 150, 110)) k = KEY_UP;                     /* sapo */
    } else if (state == CHALLENGES) k = y < 136 ? KEY_A : x < SCREEN_W / 2 ? KEY_START : KEY_SELECT;
    else if (state == ABOUT || state == GAME_OVER) k = KEY_A;
    else if (state == NEW_HIGH_SCORE && ticks >= over_unlock && inside(x, y, 24, 57, 220, 133)) {
        cursor_col = (x - 24) / 28; cursor_row = (y - 57) / 19; k = KEY_A;
    }
    if (k) press(k);
    return k != 0;
}
