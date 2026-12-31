#include "gba.h"
u16 *draw_page = (u16 *)0x0600A000;
int clip_bottom = SCREEN_H;

#ifndef PORT                          /* port.c tem os seus, para telas mais largas */
/* A VRAM ignora escrita de 8 bits: pixels sempre passam por halfwords. */
IWRAM void pixel(int x, int y, int c) {
    if ((unsigned)x >= SCREEN_W || (unsigned)y >= (unsigned)clip_bottom) return;
    u16 *p = draw_page + y * (SCREEN_W / 2) + (x >> 1);
    *p = (x & 1) ? (*p & 0xFF) | c << 8 : (*p & 0xFF00) | c;
}

static inline __attribute__((always_inline)) void span(u16 *row, int l, int r, u32 c) { /* inclusivo */
    u16 *p = row + (l >> 1);
    int n = r - l + 1;
    if (l & 1) { *p = (*p & 0xFF) | c << 8; p++; n--; }
    u32 cc = c | c << 8;
    if (n >= 2 && ((u32)p & 2)) { *p++ = cc; n -= 2; }
    u32 w = cc | cc << 16;
    while (n >= 4) { *(u32 *)p = w; p += 2; n -= 4; }
    if (n >= 2) { *p++ = cc; n -= 2; }
    if (n > 0) *p = (*p & 0xFF00) | c;
}

IWRAM void fill(int x0, int y0, int x1, int y1, int c) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > SCREEN_W) x1 = SCREEN_W;
    if (y1 > clip_bottom) y1 = clip_bottom;
    if (x0 >= x1) return;
    for (int y = y0; y < y1; y++) span(draw_page + y * 120, x0, x1 - 1, c);
}

IWRAM void line(int x0, int y0, int x1, int y1, int c) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        if ((unsigned)x0 < SCREEN_W && (unsigned)y0 < (unsigned)clip_bottom) {
            u16 *p = draw_page + y0 * 120 + (x0 >> 1);
            *p = (x0 & 1) ? (*p & 0xFF) | c << 8 : (*p & 0xFF00) | c;
        }
        if (x0 == x1 && y0 == y1) return;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

IWRAM void polygon(const int *vx, const int *vy, int n, int c) {
    static s16 left[SCREEN_H], right[SCREEN_H];
    int top = vy[0], bottom = vy[0];
    for (int i = 1; i < n; i++) {
        if (vy[i] < top) top = vy[i];
        if (vy[i] > bottom) bottom = vy[i];
    }
    if (top < 0) top = 0;
    if (bottom >= clip_bottom) bottom = clip_bottom - 1;
    if (top > bottom) return;
    for (int y = top; y <= bottom; y++) { left[y] = 0x7FFF; right[y] = -1; }

    for (int i = 0; i < n; i++) {
        int j = i + 1 == n ? 0 : i + 1;
        int x1 = vx[i], y1 = vy[i], x2 = vx[j], y2 = vy[j];
        if (y1 > y2) { int t = x1; x1 = x2; x2 = t; t = y1; y1 = y2; y2 = t; }
        int h = y2 - y1;
        if (h >= 512) continue;
        if (h == 0) {                      /* aresta horizontal: fecha a linha */
            if (y1 < top || y1 > bottom) continue;
            int a = x1 < x2 ? x1 : x2, b = x1 < x2 ? x2 : x1;
            if (a < left[y1]) left[y1] = a;
            if (b > right[y1]) right[y1] = b;
            continue;
        }
        int step = (x2 - x1) * (int)reciprocal[h], x = (x1 << 16) + 0x8000;
        if (y1 < top) { x += step * (top - y1); y1 = top; }
        if (y2 > bottom) y2 = bottom;
        for (int y = y1; y <= y2; y++, x += step) {
            int px = x >> 16;
            if (px < left[y]) left[y] = px;
            if (px > right[y]) right[y] = px;
        }
    }
    u16 *row = draw_page + top * 120;
    for (int y = top; y <= bottom; y++, row += 120) {
        int l = left[y] < 0 ? 0 : left[y], r = right[y] >= SCREEN_W ? SCREEN_W - 1 : right[y];
        if (l <= r) span(row, l, r, c);
    }
}

#endif

/* Glifos que a fonte original nao tem: / > - . , */
static const unsigned char font_more[5][7] = {
    { 0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10 },
    { 0x10, 0x08, 0x04, 0x02, 0x04, 0x08, 0x10 },
    { 0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00 },
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C },
    { 0x00, 0x00, 0x00, 0x00, 0x0C, 0x04, 0x08 } };
static int glyph(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'Z') return 10 + c - 'A';
    if (c >= 'a' && c <= 'z') return 10 + c - 'a';
    static const char extra[] = "&+:'!*|</>-.,";
    for (int i = 0; extra[i]; i++) if (extra[i] == c) return 36 + i;
    return -1;
}
#ifdef PORT                   /* letras com acento em Latin-1: a letra comum + duas linhas de sinal */
static int accent(char *c) {
    static const char from[] = "\xC0\xC1\xC2\xC3\xC7\xC9\xCA\xCD\xD3\xD4\xD5\xDA", to[] = "AAAACEEIOOOU", kind[] = "GACTDACAACTA";
    for (int i = 0; from[i]; i++) if (from[i] == *c) { *c = to[i]; return kind[i]; }
    return 0;
}
static void draw_accent(int x, int y, int kind, int c) {
    int a = kind == 'G' ? 0x08 : kind == 'A' ? 0x02 : kind == 'C' ? 0x04 : kind == 'T' ? 0x0D : 0x04;
    int b = kind == 'C' ? 0x0A : kind == 'T' ? 0x16 : kind == 'D' ? 0x08 : 0x04;
    y += kind == 'D' ? 7 : -2;
    for (int i = 0; i < 5; i++) { if (a >> i & 1) pixel(x + 4 - i, y, c); if (b >> i & 1) pixel(x + 4 - i, y + 1, c); }
}
#endif
int text_width(const char *s) { int n = 0; while (s[n]) n++; return n * 6 - 1; }
IWRAM void text(int x, int y, const char *s, int c) {
    for (; *s; s++, x += 6) {
#ifdef PORT
        char letter = *s;
        int mark = accent(&letter), g = glyph(letter);
        if (mark) draw_accent(x, y, mark, c);
#else
        int g = glyph(*s);
#endif
        if (g < 0) continue;
        const unsigned char *rows = g < 44 ? font_5x7[g] : font_more[g - 44];
        for (int r = 0; r < 7; r++)
            for (int b = rows[r], i = 4; b; i--, b >>= 1)
                if (b & 1) pixel(x + i, y + r, c);
    }
}
void text_center(int y, const char *s, int c) { text((SCREEN_W - text_width(s)) / 2, y, s, c); }
