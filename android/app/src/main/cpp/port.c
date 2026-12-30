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
