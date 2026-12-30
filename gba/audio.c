/* Direct Sound A = banjo, B = efeitos/zumbido. Sem mixagem por software.
   18157 Hz da exatamente 304 amostras por quadro, entao contar quadros basta. */
#include "gba.h"
volatile int music_paused, sfx_paused;
static volatile int sfx_request = -1, buzz_on;
static int note_index, note_left_us, b_frames, b_kind;    /* b_kind: 0 nada, 1 zumbido, 2+ efeito */

static const s8 *const sfx_data[SFX_COUNT] = { snd_croak, snd_hit, snd_collect, snd_rare, snd_warn, snd_plop,
                                              snd_screech, snd_bloop, snd_power, snd_growl, snd_whoosh };
static const u8 sfx_frames[SFX_COUNT] = { 12, 20, 22, 22, 18, 14, 24, 14, 30, 26, 16 };
static const u8 sfx_priority[SFX_COUNT] = { 2, 4, 3, 3, 5, 1, 3, 2, 3, 4, 2 };
static const MusicNote *track = music; static int track_length;
void set_music(int night) {
    const MusicNote *t = night ? music_night : music;
    if (t == track) return;
    track = t; track_length = night ? music_night_length : music_length; note_index = -1; note_left_us = 0;
}

#ifndef PORT
static void start(int dma, u32 fifo, const s8 *p) {
    REG32(dma + 8) = 0;
    REG32(dma) = (u32)p;
    REG32(dma + 4) = fifo;
    REG32(dma + 8) = 0xB6400000;           /* repete, 32 bits, disparo pela FIFO */
}
static void stop(int dma, u32 fifo, u16 reset) {
    REG32(dma + 8) = 0; REG16(0x82) |= reset; REG32(fifo - 0x04000000) = 0;
}
void audio_init(void) {
    REG16(0x84) = 0x80;
    REG16(0x82) = 0xFB0E;                  /* A e B em 100%, L+R, timer 0, limpa FIFOs */
    REG16(0x100) = 65536 - 924;
    REG16(0x102) = 0x80;
    note_index = -1; track_length = music_length;
}
#endif
void play_sfx(int id) {
    if (!sfx_paused && (sfx_request < 0 || sfx_priority[id] >= sfx_priority[sfx_request])) sfx_request = id;
}
void set_buzz(int on) { buzz_on = on; }

void audio_vblank(void) {
    if (music_paused) {
        if (note_left_us >= 0) { stop(0xBC, 0x040000A0, 0x0800); note_left_us = -1; }
    } else {
        note_left_us -= 16743;
        if (note_left_us <= 0) {
            if (++note_index >= track_length) note_index = 0;
            note_left_us += track[note_index].duration_ms * 1000;
            if (note_left_us <= 0) note_left_us = 1;
            int n = track[note_index].note;
            if (n) start(0xBC, 0x040000A0, note_sample[n]); else stop(0xBC, 0x040000A0, 0x0800);
        }
    }

    if (b_kind && --b_frames <= 0) {
        if (b_kind == 1) b_kind = 0;       /* reinicia o laco logo abaixo */
        else { b_kind = 0; stop(0xC8, 0x040000A4, 0x8000); }
    }
    int r = sfx_request; sfx_request = -1;
    if (r >= 0 && !sfx_paused && sfx_priority[r] >= b_kind) {
        start(0xC8, 0x040000A4, sfx_data[r]); b_kind = sfx_priority[r]; b_frames = sfx_frames[r];
    }
    int want = buzz_on && !sfx_paused;
    if (sfx_paused ? b_kind : (b_kind == 1 && !want)) { b_kind = 0; stop(0xC8, 0x040000A4, 0x8000); }
    if (!b_kind && want) { start(0xC8, 0x040000A4, snd_buzz); b_kind = 1; b_frames = 60; }
}
