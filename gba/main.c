/* Lilly & Flip - port para Game Boy Advance de legacy/source/main_win32.c.
   O mundo continua em 320x200 (ponto fixo 16.16); so o desenho reduz para 3/4.
   0..188 do mundo vira 0..141 da tela e sobram 19 linhas para o placar.

   Versao 3:
   - fases com objetivo e chefes variados (jacare, garca gigante, tartaruga, sapo rival)
   - ceu que muda (dia -> noite), chuva, vagalumes, musica da noite
   - combos, mosca dourada, power-ups, "por um triz", pegar no ar, rebater tronco
   - garca, peixe, vento, varios troncos, com avisos claros (sombra dos troncos,
     mira da garca, nivel da folha, alerta de quase virar) e um sapo para cada estilo
   - modo infinito, recorde por fase, desafios que liberam chapeus */
#include "gba.h"

typedef s32 fx;
#define F(v) ((fx)((v) * 65536.0 + ((v) < 0 ? -0.5 : 0.5)))
#define I(v) ((fx)((v) * 65536))
#define TRUNC(v) ((v) / 65536)
#define WORLD_BOTTOM 141
#ifndef PORT
#define EDGE 0                  /* mundo visivel alem de 0..320, em telas mais largas que a do GBA */
#endif
static inline fx mul(fx a, fx b) { return (fx)(((s64)a * b) >> 16); }
static int iabs(int v) { return v < 0 ? -v : v; }
static int sgn(int v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }
static fx fsin(fx rad) { return sin_table[(u32)(((s64)rad * 2670177) >> 32) & 255] * 4; }
#define PI F(3.14159265)

/* --- estado --- */
enum { MENU, PLAYING, GAME_OVER, NEW_HIGH_SCORE, ABOUT, CHALLENGES };
enum { PH_INTRO, PH_NORMAL, PH_BOSS, PH_CLEAR };
enum { PW_SHIELD, PW_TONGUE, PW_MAGNET, PW_COUNT };
enum { MODE_STAGES, MODE_ENDLESS };
enum { BOSS_CROC, BOSS_HERON, BOSS_TURTLE, BOSS_RIVAL };
enum { HAT_NONE, HAT_CROWN, HAT_TOP, HAT_FLOWER, HAT_CAP, HAT_BAND, HAT_WIZARD, HAT_COUNT };
#define MAX_LIVES 5
#define MAX_SCORE 99999
#define MAX_PARTICLES 30
#define MAX_RIPPLES 15
#define MAX_LOGS 3
#define MAX_STAGE_BEST 12
typedef struct { fx x, y, vx, vy; int life; } Particle;
typedef struct { fx x, y, width; int life; } Ripple;
typedef struct { fx x, y, speed; } Falling;
typedef struct { char initials[4]; int score; } HighScore;
typedef struct { HighScore hs[5]; s32 endless_best; s32 stage_best[MAX_STAGE_BEST]; u8 unlocked, hat, pad[2]; } SaveData;

static Particle particles[MAX_PARTICLES];
static Ripple ripples[MAX_RIPPLES];
static Falling logs[MAX_LOGS], fly;
static fx log_vx[MAX_LOGS], log_vy[MAX_LOGS];
static int log_count, log_knock[MAX_LOGS], log_passed[MAX_LOGS], fly_golden;
static struct { fx x, y, vx; int state, timer, dir, boss, flash, wait; } croc;
static struct { fx x, y; int state, timer, boss; } heron;
static struct { fx x, y, vx, vy; int state, timer, dir, hit_pad; } fish;
static struct { fx x, y, t; int type, on; } bubble;
static struct { int state, timer, side; } turtle;
static struct { int state, timer, tx, ty, steals; } rival;
static SaveData save;
#define high_scores save.hs
static const HighScore default_scores[5] = { {"ABC", 1200}, {"XYZ", 900}, {"PRO", 600}, {"DEV", 300}, {"DOS", 100} };

static int state = MENU, pending_state, fade_state, fade_level, paused;  /* fade_level 0..13 */
static int ticks;                                    /* quadros de logica; ~60 por segundo */
#define MS(ms) ((ms) * 3 / 50)
static int start_unlock, over_unlock;
static int frog_color, score, lives, alive, difficulty, shake, mode, lvl;
static int popup_value, popup_x, popup_y, popup_timer, popup_color;
static int tutorial_done, tutorial_start, hint_until;
/* tutorial interativo: cada passo espera o jogador fazer a acao */
static int tut_step, tut_timer, tut_flag, tut_caught, tut_hit, tut_fails;
static fx tut_log_y;
static int seen_dragonfly, seen_balance, seen_power, seen_air, seen_near, seen_knock;
static const char *hint;
static int next_dragonfly, dragonfly_on, slow_motion;
static fx dragon_x, dragon_y, dragon_vx, dragon_time, fly_time;
static fx frog_x, frog_y, frog_vx, frog_vy;
static int grounded, stun, facing, landing, invuln, jump_dir, jump_buffer, buffer_dir, flip_alert;
static int tongue_on, tongue_timer, tongue_x, tongue_y, tongue_cooldown;
static fx tilt, tilt_speed;
static int keys_now;
/* sapo escolhido */
static fx jump_power, jump_tilt, balance_w;
static int reach_base, stun_pct;
/* fases */
static int stage, phase, phase_timer, goal, caught, look, rain, clear_bonus, stage_time, stage_start_score;
static int boss_type, boss_hp, boss_flash, boss_hurt, new_stage_best;
static int combo, combo_timer, combo_flash, pw_timer[PW_COUNT];
static int next_heron, next_fish, next_wind, next_bubble, wind_dir, wind_timer, wind_warn;
static int endless_time, endless_look_timer, new_endless_best;
/* desafios da partida */
static int run_golden, run_near, run_power, run_max_mult;
static char initials[4] = "A  ";
static int initial_index, cursor_col, cursor_row, new_position = -1, latest_position = -1, highlight;
static const char keyboard[4][8] = { "ABCDEFG", "HIJKLMN", "OPQRSTU", "VWXYZ&<" };

static u32 seed = 0x1234567;
static int rnd(int n) { seed = seed * 1664525 + 1013904223; return (int)(((seed >> 16) * (u32)n) >> 16); }

/* --- save (SRAM, 8 bits) --- */
#ifndef PORT                  /* outras plataformas: ver android/app/src/main/cpp/port.c */
#define SRAM ((volatile u8 *)0x0E000000)
#endif
static u8 checksum(const u8 *p, int n) { u8 c = 0x5A; while (n--) c = c * 31 + *p++; return c; }
static void save_all(void) {
    const u8 *p = (const u8 *)&save;
    for (int i = 0; i < 4; i++) SRAM[i] = "LNF3"[i];
    for (unsigned i = 0; i < sizeof save; i++) SRAM[4 + i] = p[i];
    SRAM[4 + sizeof save] = checksum(p, sizeof save);
}
static void load_all(void) {
    u8 *p = (u8 *)&save;
    int v3 = 1, old = 1;
    for (int i = 0; i < 4; i++) { v3 &= SRAM[i] == "LNF3"[i]; old &= SRAM[i] == "LNF2"[i] || SRAM[i] == "LNF1"[i]; }
    for (unsigned i = 0; i < sizeof save; i++) p[i] = SRAM[4 + i];
    if (v3 && SRAM[4 + sizeof save] == checksum(p, sizeof save)) { if (save.hat >= HAT_COUNT) save.hat = 0; tutorial_done = save.pad[0]; return; }
    int keep_scores = old && SRAM[4 + sizeof save.hs] == checksum(p, sizeof save.hs);
    u8 *q = (u8 *)&save.endless_best;
    for (unsigned i = 0; i < sizeof save - sizeof save.hs; i++) q[i] = 0;
    if (!keep_scores) for (int i = 0; i < 5; i++) high_scores[i] = default_scores[i];
}

/* --- ceu: cada fase tem um visual; 160..164 faixas do ceu, 166..168 sol/lua --- */
#define SKY 160
#define BODY 166
enum { LOOK_DAY, LOOK_AFTERNOON, LOOK_SUNSET, LOOK_DUSK, LOOK_NIGHT, LOOK_COUNT };
static const u8 sky_rgb[LOOK_NIGHT][8][3] = {
    { {72,136,224}, {104,160,232}, {136,184,240}, {168,208,248}, {232,232,200}, {248,200,48}, {248,216,80}, {248,240,144} },
    { {56,104,200}, {96,136,216}, {152,160,208}, {216,176,160}, {248,176,104}, {240,168,40}, {248,192,64}, {248,224,120} },
    { {40,32,104}, {104,48,120}, {184,72,104}, {240,112,72}, {248,184,64}, {232,88,24}, {240,120,40}, {248,168,64} },
    { {8,8,56}, {24,24,96}, {56,40,120}, {104,56,128}, {184,80,104}, {120,136,176}, {144,160,184}, {184,200,232} } };
static const u8 body_y[LOOK_COUNT] = { 30, 42, 50, 40, 28 };
static const u8 has_stars[LOOK_COUNT] = { 0, 0, 0, 1, 1 };
static const char *const look_name[LOOK_COUNT] = { "MORNING", "AFTERNOON", "SUNSET", "DUSK", "NIGHT" };
#ifndef PORT
#define PAL ((volatile u16 *)0x05000000)
#endif
static void set_look(int l) {
    static const u8 night_src[8] = { 240, 241, 242, 243, 239, 131, 132, 133 };
    for (int i = 0; i < 8; i++) {
        u16 c;
        if (l == LOOK_NIGHT) c = game_palette[night_src[i]];
        else c = sky_rgb[l][i][0] >> 3 | sky_rgb[l][i][1] >> 3 << 5 | sky_rgb[l][i][2] >> 3 << 10;
        PAL[i < 5 ? SKY + i : BODY + i - 5] = c;
    }
}

/* --- efeitos --- */
static void splash(fx x, fx y, int n) {
    for (int i = 0; i < MAX_PARTICLES && n > 0; i++) {
        Particle *p = &particles[i];
        if (p->life > 0) continue;
        p->x = x; p->y = y;
        p->vx = (rnd(50) - 25) * F(.15); p->vy = -(rnd(35) + 12) * F(.1);
        p->life = 15 + rnd(10); n--;
    }
}
static void ripple(fx x, fx y) {
    for (int i = 0; i < MAX_RIPPLES; i++) if (ripples[i].life <= 0) {
        ripples[i] = (Ripple){ x, y, I(2), 20 };
        return;
    }
}
static void update_effects(void) {
    for (int i = 0; i < MAX_PARTICLES; i++) if (particles[i].life > 0) {
        Particle *p = &particles[i];
        p->x += p->vx; p->y += p->vy; p->vy += F(.35); p->life--;
    }
    for (int i = 0; i < MAX_RIPPLES; i++) if (ripples[i].life > 0) { ripples[i].width += F(1.8); ripples[i].life--; }
    if (popup_timer > 0) popup_timer--;
    if (shake > 0) shake--;
}
static void popup(int v, int x, int y, int c) { popup_value = v; popup_x = x; popup_y = y; popup_color = c; popup_timer = 28; }
static void show_hint(const char *s, int ms) { hint = s; hint_until = ticks + MS(ms); }
static void add_score(int n) { score += n; if (score > MAX_SCORE) score = MAX_SCORE; }
static int multiplier(void) { int m = 1 + combo / 3; return m > 5 ? 5 : m; }

/* --- desafios --- */
static const char *const hat_name[HAT_COUNT] = { "NONE", "CROWN", "TOP HAT", "FLOWER", "CAP", "HEADBAND", "WIZARD" };
static const char *const challenge_text[HAT_COUNT] = { "", "CATCH 3 GOLDEN FLIES IN ONE GAME", "BEAT A BOSS WITHOUT GETTING HIT",
    "REACH STAGE 4 WITHOUT POWER-UPS", "REACH COMBO X5", "5 NEAR MISSES IN ONE GAME", "REACH STAGE 6" };
static void unlock(int hat) {
    if (save.unlocked & (1 << hat)) return;
    save.unlocked |= 1 << hat; save_all();
    static char msg[24];
    const char *a = "NEW HAT: "; int n = 0;
    while (*a) msg[n++] = *a++;
    for (const char *b = hat_name[hat]; *b; ) msg[n++] = *b++;
    msg[n++] = '!'; msg[n] = 0;
    show_hint(msg, 2400); play_sfx(SFX_POWER);
}
static void add_combo(int n) {
    int before = multiplier();
    combo += n; combo_timer = MS(4500);
    if (multiplier() > before) combo_flash = 45;
    if (multiplier() >= 5) unlock(HAT_CAP);
}

/* --- fluxo --- */
static void go(int s) { if (!fade_state) { pending_state = s; fade_state = 1; } }

static void new_log(int i, fx y) {
    logs[i].x = I(80 + rnd(160)); logs[i].y = y;
    log_knock[i] = 0; log_passed[i] = 0; log_vx[i] = log_vy[i] = 0;
}
static void new_fly(void) {
    fly.x = I(40 + rnd(240)); fly.y = I(30 + rnd(30));
    fly_golden = lvl >= 2 && rnd(6) == 0;
}

/* --- desenho do mundo: coordenadas em 1/4 de unidade de 320x200 --- */
#define Q(v) (((v) * 3 + 8) >> 4)       /* 1/4 de unidade -> pixel */
#define W(v) Q((v) * 4)                 /* unidade inteira -> pixel */
#define FQ(v) ((v) >> 14)               /* 16.16 -> 1/4 */
static void poly_w(const int *x, const int *y, int n, int c) {
    int sx[8], sy[8];
    for (int i = 0; i < n; i++) { sx[i] = W(x[i]); sy[i] = W(y[i]); }
    polygon(sx, sy, n, c);
}
static void line_w(int x0, int y0, int x1, int y1, int c) { line(W(x0), W(y0), W(x1), W(y1), c); }

static IWRAM void draw_shape(const s16 *p, int cx, int cy, int scale_x, int scale_y, int base, int force) {
    int x[10], y[10], n;
    while ((n = *p++)) {
        int c = *p++;
        for (int i = 0; i < n; i++) { x[i] = Q(cx + ((*p++ * scale_x) >> 7)); y[i] = Q(cy + ((*p++ * scale_y) >> 7)); }
        polygon(x, y, n, force ? force : c >= 100 && c <= 103 ? c - 100 + base : c);
    }
}
/* Chapeus, em meias unidades do desenho do sapo, a partir do alto da cabeca (25,-72). */
static void draw_hat(int hat, int cx, int cy, int sx, int sy, int dir) {
    static const s16 shapes[HAT_COUNT][24] = {
        {0},
        /* coroa */   { 5, 251, -14,0, -14,-12, -7,-6, 0,-16, 7,-6,   4, 251, 0,-16, 7,-6, 14,-12, 14,0, 0 },
        /* cartola */ { 4, 0, -18,0, 18,0, 18,-4, -18,-4,   4, 0, -11,-4, 11,-4, 11,-24, -11,-24, 0 },
        /* flor */    { 4, 215, -4,-6, 4,-6, 6,-14, -6,-14,   4, 215, -12,-4, -4,-4, -6,-10, -14,-10, 0 },
        /* bone */    { 4, 239, -13,0, 13,0, 10,-11, -10,-11,   4, 239, 13,0, 24,0, 24,-3, 13,-3, 0 },
        /* faixa */   { 4, 239, -16,0, 16,0, 16,-5, -16,-5,   3, 239, -16,-2, -24,4, -22,-6, 0 },
        /* mago */    { 3, 243, -16,0, 16,0, 3,-36,   4, 251, -16,0, 16,0, 16,-3, -16,-3, 0 } };
    const s16 *p = shapes[hat];
    while (*p) {
        int n = *p++, c = *p++, x[6], y[6];
        for (int i = 0; i < n; i++) {
            x[i] = Q(cx + (((25 + *p++) * sx * dir) >> 7));
            y[i] = Q(cy + (((-70 + *p++) * sy) >> 7));
        }
        polygon(x, y, n, c);
    }
    if (hat == HAT_FLOWER) fill(Q(cx + ((25 * sx * dir) >> 7)) - 1, Q(cy + ((-80 * sy) >> 7)) - 1,
                                Q(cx + ((25 * sx * dir) >> 7)) + 2, Q(cy + ((-80 * sy) >> 7)) + 2, 251);
    if (hat == HAT_TOP) fill(Q(cx + ((14 * sx * dir) >> 7)), Q(cy + ((-78 * sy) >> 7)),
                             Q(cx + ((36 * sx * dir) >> 7)), Q(cy + ((-75 * sy) >> 7)), 239);
    if (hat == HAT_WIZARD) pixel(Q(cx + ((25 * sx * dir) >> 7)), Q(cy + ((-86 * sy) >> 7)), 251);
}
/* As cores do sapo ficam em sequencia na paleta: 230..233 (Flip) e 225..228 (Lilly).
   look_x/look_y movem as pupilas (-1..1). */
static void draw_frog_ex(int color, int hat, int cx, int cy, int sx, int sy, int dir, int jumping, int look_x, int look_y) {
    draw_shape(jumping ? frog_jump : frog_idle, cx, cy, sx * dir, sy, color ? 225 : 230, 0);
    static const s8 eye_x[2] = { 38, 12 };
    for (int e = 0; e < 2; e++) {                    /* pupilas olhando para o perigo */
        int ex = Q(cx + ((eye_x[e] * sx * dir) >> 7)), ey = Q(cy + ((-60 * sy) >> 7));
        int r = sx > 200 ? 3 : 2;
        fill(ex - r, ey - r, ex + r + 1, ey + r + 1, 1);
        int px = ex + look_x - 1, py = ey + look_y - 1;
        fill(px, py, px + 3, py + 3, 0);
    }
    if (hat) draw_hat(hat, cx, cy, sx, sy, dir);
}
static void draw_frog(int cx, int cy, int sx, int sy, int dir, int jumping) {
    draw_frog_ex(frog_color, save.hat, cx, cy, sx, sy, dir, jumping, dir, 0);
}

static void draw_lotus(int cx, int cy) {
    static const signed char pts[6][10] = {
        {3, 0, -16, 5, -2, -5, -2}, {3, -7, -13, 5, -2, -5, -2}, {3, 7, -13, 5, -2, -5, -2},
        {4, -13, -8, 5, 0, 4, -4, -10, -2}, {4, 13, -8, 10, -2, -5, 0, -4, -4}, {3, 0, -10, 5, 0, -5, 0} };
    static const u8 colors[6] = { 215, 216, 217, 215, 216, 217 };
    for (int i = 0; i < 6; i++) {
        int x[4], y[4];
        for (int j = 0; j < pts[i][0]; j++) { x[j] = cx + pts[i][1 + j * 2]; y[j] = cy + pts[i][2 + j * 2]; }
        poly_w(x, y, pts[i][0], colors[i]);
    }
}
/* danger: lado que esta afundando (-1/1) pisca em vermelho */
static void draw_pad(int cx, int cy, const s8 *ex, const s8 *ey, fx slope, int thick, int danger) {
    static const u8 colors[8] = { 220, 221, 222, 221, 220, 221, 222, 221 };
    int x[9], y[9], px[4], py[4];
    for (int i = 0; i < 9; i++) {
        int k = i & 7;
        x[i] = Q((cx + ex[k]) * 4);
        y[i] = Q((cy + ey[k]) * 4 + FQ(ex[k] * slope));
    }
    int mx = W(cx), my = W(cy);
    for (int i = 0; i < 8; i++) {
        px[0] = mx; py[0] = my; px[1] = x[i]; py[1] = y[i]; px[2] = x[i + 1]; py[2] = y[i + 1];
        if (i == 3) { px[1] = mx + (x[i] - mx) * 65 / 100; py[1] = my + (y[i] - my) * 65 / 100; }
        polygon(px, py, 3, colors[i]);
    }
    int t = W(thick);
    for (int i = 0; i < 8; i++) {
        if (i == 3) continue;
        px[0] = px[3] = x[i]; px[1] = px[2] = x[i + 1];
        py[0] = y[i]; py[1] = y[i + 1]; py[2] = y[i + 1] - t; py[3] = y[i] - t;
        int low = danger && (ex[i] + ex[(i + 1) & 7]) * danger > 0;
        polygon(px, py, 4, low ? 239 : 223);
    }
}
static void draw_small_pad(int cx, int cy) {
    static const s8 ex[8] = { 0, 12, 16, 12, 0, -12, -16, -12 }, ey[8] = { -4, -3, 0, 3, 4, 3, 0, -3 };
    draw_pad(cx, cy, ex, ey, 0, 2, 0);
    draw_lotus(cx, cy - 2);
    fill(W(cx - 12), W(cy + 4), W(cx + 12), W(cy + 8), 241);
}
static void draw_log(int lx, int ly) {              /* em 1/4 */
    static const s8 ox[6] = { 0, -6, -6, 0, 8, 8 }, oy[6] = { -12, -6, 2, 8, 2, -6 };
    int dx[6], ex[6], y[6], px[4], py[4];
    for (int i = 0; i < 6; i++) { dx[i] = Q(lx + ox[i] * 4); ex[i] = Q(lx + (ox[i] - 45) * 4); y[i] = Q(ly + oy[i] * 4); }
    polygon(ex, y, 6, 238);
    for (int i = 0; i < 3; i++) {
        px[0] = ex[i]; px[1] = dx[i]; px[2] = dx[i + 1]; px[3] = ex[i + 1];
        py[0] = py[1] = y[i]; py[2] = py[3] = y[i + 1];
        polygon(px, py, 4, 236 + i);
    }
    polygon(dx, y, 6, 235);
}

static EWRAM u16 background[SCREEN_W * SCREEN_H / 2] __attribute__((aligned(4)));
static EWRAM u16 background_game[SCREEN_W * SCREEN_H / 2] __attribute__((aligned(4)));
#ifndef PORT
static void dma_copy(void *dst, const void *src, int words) {
    REG32(0xD4) = (u32)src; REG32(0xD8) = (u32)dst; REG32(0xDC) = 0x84000000 | words;
}
#endif
/* Cenario completo na pagina atual. l < 0: menu (lua da paleta original). */
static void draw_scenery(int l) {
    static const u8 band_end[8] = { 30, 50, 60, 70, 75, 110, 130, 214 };
    static const u8 band_color[8] = { SKY, SKY + 1, SKY + 2, SKY + 3, SKY + 4, 244, 243, 242 };
    static const s16 star_x[15] = { 25, 60, 95, 130, 165, 200, 235, 270, 305, 45, 115, 185, 255, 290, 80 };
    static const s16 star_y[15] = { 10, 25, 15, 35, 8, 20, 30, 12, 22, 50, 45, 55, 62, 40, 68 };
    static const int mx[12] = { 0, 12, 20, 24, 20, 12, 0, -12, -20, -24, -20, -12 };
    static const int my[12] = { -24, -20, -12, 0, 12, 20, 24, 20, 12, 0, -12, -20 };
    int lk = l < 0 ? LOOK_NIGHT : l, base = l < 0 ? 131 : BODY, cy = body_y[lk];
    for (int i = 0, y = 0; i < 8; y = band_end[i++]) fill(0, W(y), SCREEN_W, W(band_end[i]), band_color[i]);
    for (int i = 0; i < background_line_count; i++) {
        const ScreenLine *ln = &background_lines[i];
        line_w(ln->x0, ln->y0, ln->x1, ln->y1, ln->color);
    }
    if (has_stars[lk]) for (int i = 0; i < 15; i++) pixel(W(star_x[i]), W(star_y[i]), 1);
    for (int i = 0; i < 12; i++) {
        int j = (i + 1) % 12;
        int x[3] = { 275, 275 + mx[i], 275 + mx[j] }, y[3] = { cy, cy + my[i], cy + my[j] };
        poly_w(x, y, 3, base + (i < 4 ? 0 : i < 6 ? 1 : 2));
    }
    for (int i = 0; i < background_plant_count; i++) {
        const RenderShape *p = &background_plants[i];
        poly_w(p->vertex_x, p->vertex_y, p->vertex_count, p->color);
    }
    draw_small_pad(55, 145);
#ifdef PORT
    port_scenery(has_stars[lk]);
#endif
}
static void build_menu_background(void) {
    u16 *page = draw_page;
    draw_page = background; clip_bottom = SCREEN_H;
    draw_scenery(-1);
    draw_page = page;
}
static void build_game_background(int l) {
    u16 *page = draw_page;
    draw_page = background_game; clip_bottom = SCREEN_H;
    draw_scenery(l);
    clip_bottom = WORLD_BOTTOM;
    draw_small_pad(250, 100); draw_small_pad(270, 120);
    clip_bottom = SCREEN_H; draw_page = page;
}
static void apply_look(int l) {
    look = l; set_look(l); build_game_background(l); set_music(l >= LOOK_DUSK);
}

/* --- fases --- */
static void reset_hazards(void) {
    for (int i = 0; i < MAX_LOGS; i++) { new_log(i, I(-90 - i * 120)); logs[i].speed = F(2.8); }
    new_fly(); fly.speed = I(2); fly_time = 0;
    croc.state = 0; croc.boss = 0; heron.state = 0; heron.boss = 0; fish.state = 0; bubble.on = 0;
    turtle.state = 0; rival.state = 0;
    wind_timer = wind_warn = 0; dragonfly_on = 0; boss_hp = 0;
    next_dragonfly = MS(12000) + rnd(MS(4000));
    next_heron = MS(5000) + rnd(MS(4000));
    next_fish = MS(6000) + rnd(MS(4000));
    next_wind = MS(7000) + rnd(MS(4000));
    next_bubble = MS(9000) + rnd(MS(6000));
}
static void begin_stage(int s) {
    /* 1..5: dia, tarde, por do sol, anoitecer, noite; depois por do sol/anoitecer/noite com chuva */
    stage = s; lvl = s; rain = s >= 6;
    difficulty = s - 1 > 6 ? 6 : s - 1;
    goal = 4 + 2 * s > 16 ? 16 : 4 + 2 * s; caught = 0;
    phase = PH_INTRO; phase_timer = MS(2600);
    log_count = s >= 6 ? 3 : s >= 3 ? 2 : 1;
    stage_time = 0; stage_start_score = score; new_stage_best = 0;
    reset_hazards();
    apply_look(s <= 5 ? s - 1 : LOOK_SUNSET + (s - 6) % 3);
}
/* Modo infinito: o nivel sobe a cada 30 s, o ceu muda a cada 45 s. */
static void endless_levels(void) {
    lvl = 1 + endless_time / MS(30000); if (lvl > 9) lvl = 9;
    difficulty = lvl - 1 > 6 ? 6 : lvl - 1;
    log_count = lvl >= 6 ? 3 : lvl >= 3 ? 2 : 1;
    rain = lvl >= 6;
}
static void begin_endless(void) {
    stage = 1; endless_time = 0; endless_look_timer = MS(45000);
    phase = PH_INTRO; phase_timer = MS(2200);
    stage_time = 0; stage_start_score = 0;
    endless_levels();
    reset_hazards();
    apply_look(LOOK_DAY);
}
static void start_boss(void) {
    static const char *const intro[4] = { "BOSS: USE YOUR TONGUE ON THE CROC", "BOSS: HIT THE HERON WHEN IT IS STUCK",
                                          "BOSS: HIT THE TURTLE'S HEAD", "BOSS: HIT IT WHEN ITS TONGUE IS OUT" };
    static const u8 types[5] = { BOSS_CROC, BOSS_HERON, BOSS_TURTLE, BOSS_CROC, BOSS_RIVAL };
    phase = PH_BOSS; boss_type = types[(stage - 1) % 5]; boss_flash = 0; boss_hurt = 0;
    boss_hp = 2 + (stage > 6 ? 6 : stage) / 2;
    croc.state = 0; croc.boss = 0;
    if (heron.state == 1) heron.state = 0;
    wind_warn = 0;
    if (boss_type == BOSS_CROC) { croc.boss = 1; croc.wait = 70; croc.dir = 1; croc.flash = 0; }
    else if (boss_type == BOSS_HERON) { heron.boss = 1; if (heron.state == 0) heron.timer = -60; }
    else if (boss_type == BOSS_TURTLE) { turtle.state = 0; turtle.timer = 60; turtle.side = -1; }
    else { rival.state = 1; rival.timer = 60; rival.steals = 0; }
    show_hint(intro[boss_type], 3000); play_sfx(SFX_GROWL);
}
static void stage_clear(void) {
    phase = PH_CLEAR; phase_timer = 150;
    clear_bonus = 50 * stage + 20 * lives;
    add_score(clear_bonus);
    croc.state = 0; croc.boss = 0; heron.boss = 0; turtle.state = 0; rival.state = 0;
    wind_timer = wind_warn = 0;
    if (!boss_hurt) unlock(HAT_TOP);
    if (stage == 3 && !run_power) unlock(HAT_FLOWER);      /* chegando a fase 4 sem power-up */
    if (stage == 5) unlock(HAT_WIZARD);
    int got = score - stage_start_score;
    if (stage <= MAX_STAGE_BEST && got > save.stage_best[stage - 1]) {
        save.stage_best[stage - 1] = got; new_stage_best = 1; save_all();
    }
    play_sfx(SFX_RARE);
}
static void boss_defeated(void) {
    add_score(100); shake = 16; play_sfx(SFX_GROWL);
    phase_timer = 70;                                /* pequena pausa antes do "STAGE CLEAR" */
}

static void choose_frog(void) {
    if (frog_color) {   /* Lilly: pulo leve, lingua longa, demora a se recuperar */
        jump_power = F(-6.5); jump_tilt = F(.24); balance_w = F(.031); reach_base = 140; stun_pct = 130;
    } else {            /* Flip: pula alto, mais pesado, lingua curta */
        jump_power = F(-7.2); jump_tilt = F(.36); balance_w = F(.040); reach_base = 110; stun_pct = 100;
    }
}
static void reset_round(void) {
    score = 0; lives = MAX_LIVES; alive = 1; stun = landing = invuln = jump_buffer = flip_alert = 0; paused = 0;
    frog_x = I(160); frog_y = I(127); frog_vx = frog_vy = 0; grounded = 1; facing = 1;
    tilt = I(5); tilt_speed = 0; slow_motion = 0;
    tongue_on = tongue_timer = tongue_cooldown = 0; hint = 0; popup_timer = 0; shake = 0;
    combo = combo_timer = combo_flash = 0;
    run_golden = run_near = run_power = run_max_mult = 0; new_endless_best = 0;
    for (int i = 0; i < PW_COUNT; i++) pw_timer[i] = 0;
    for (int i = 0; i < MAX_PARTICLES; i++) particles[i].life = 0;
    for (int i = 0; i < MAX_RIPPLES; i++) ripples[i].life = 0;
    tutorial_start = ticks;
    tut_step = tutorial_done ? 0 : 1; tut_timer = tut_flag = tut_caught = tut_hit = tut_fails = 0;
    choose_frog();
#ifndef START_STAGE
#define START_STAGE 1
#endif
    if (mode == MODE_ENDLESS) begin_endless(); else begin_stage(START_STAGE);
    start_unlock = ticks + MS(1500);
    set_buzz(1);
}
static void round_over(void) {
    alive = -1; over_unlock = ticks + MS(3000);
    new_position = -1;
    if (mode == MODE_ENDLESS) {
        if (score > save.endless_best) { save.endless_best = score; new_endless_best = 1; save_all(); }
        go(GAME_OVER);
        return;
    }
    for (int i = 0; i < 5; i++) if (score >= high_scores[i].score) { new_position = i; break; }
    initials[0] = 'A'; initials[1] = initials[2] = ' ';
    initial_index = cursor_col = cursor_row = 0;
    go(new_position >= 0 ? NEW_HIGH_SCORE : GAME_OVER);
}
static void confirm_score(void) {
    for (int i = 4; i > new_position; i--) high_scores[i] = high_scores[i - 1];
    high_scores[new_position].score = score;
    for (int i = 0; i < 4; i++) high_scores[new_position].initials[i] = initials[i];
    latest_position = new_position; highlight = 150;
    save_all();
}

static void jump(int dir) {
    frog_vx = (stun ? I(1) : F(1.95)) * dir; frog_vy = stun ? F(-3.7) : jump_power;
    grounded = 0; landing = 0; tilt_speed += mul(jump_tilt, I(1)) * dir; facing = dir; jump_dir = dir;
    play_sfx(SFX_CROAK);
}

static int pad_y_at(fx x, fx slope) { return 142 + TRUNC(mul(x - I(160), slope)); }

/* Cabeca do jacare (mundo), contando o bote. */
static int croc_offset(void) {
    if (croc.state != 2) return 0;
    if (croc.timer > 40) return (croc.timer >> 2) & 1 ? croc.dir : -croc.dir;     /* tremendo */
    return (20 - iabs(20 - croc.timer)) * croc.dir;
}
static int croc_head_x(void) { return TRUNC(croc.x) + croc_offset() + 25 * croc.dir; }
#define RIVAL_X 256
#define RIVAL_Y 92
static int turtle_x(void) { return 160 + turtle.side * 92; }

/* Alvo vulneravel do chefe (fora o jacare), em coordenadas do mundo. */
static int boss_target(int *x, int *y) {
    if (phase != PH_BOSS || boss_hp <= 0) return 0;
    if (boss_type == BOSS_HERON && heron.state == 5) { *x = TRUNC(heron.x); *y = TRUNC(heron.y) - 20; return 1; }
    if (boss_type == BOSS_TURTLE && turtle.state == 2) { *x = turtle_x() + turtle.side * 26; *y = 146; return 1; }
    if (boss_type == BOSS_RIVAL && rival.state == 2) { *x = RIVAL_X - 2; *y = RIVAL_Y - 8; return 1; }
    return 0;
}
static void hit_boss(void) {
    boss_flash = 24; shake = 8; play_sfx(SFX_HIT);
    add_score(40 * multiplier()); popup(40 * multiplier(), TRUNC(frog_x) + 20, 100, 239);
    if (--boss_hp <= 0) {
        boss_defeated();
        if (boss_type == BOSS_HERON) heron.state = 3;
        else if (boss_type == BOSS_TURTLE) turtle.state = 4, turtle.timer = 60;
        else if (boss_type == BOSS_RIVAL) { rival.state = 4; rival.timer = 50; splash(I(RIVAL_X), I(RIVAL_Y), 16); }
        return;
    }
    if (boss_type == BOSS_HERON) { heron.state = 3; heron.timer = 0; }
    else if (boss_type == BOSS_TURTLE) { turtle.state = 3; turtle.timer = 40; }
    else if (boss_type == BOSS_RIVAL) { rival.state = 3; rival.timer = 70; }
}

/* Lingua: alcance depende do sapo; com CIMA segurado mira so em cima. */
enum { T_NONE, T_BUBBLE, T_DRAGON, T_FLY, T_LOG, T_CROC, T_BOSS };
static void use_tongue(int up) {
    if (tongue_on || tongue_cooldown > 0) return;
    int mx = TRUNC(frog_x) + 10 + 12 * facing, my = TRUNC(frog_y) - 11;
    int reach = pw_timer[PW_TONGUE] ? reach_base * 2 : reach_base;
    int best = T_NONE, best_d = 0x7FFFFFFF, bx = 0, by = 0, best_log = 0, above = up;
#ifdef PORT
search:
#endif
    for (int kind = T_BUBBLE; kind <= T_BOSS; kind++) {
        for (int i = 0; i < (kind == T_LOG ? log_count : 1); i++) {
            int x, y, w = 1;
            if (kind == T_BUBBLE) { if (!bubble.on) continue; x = TRUNC(bubble.x); y = TRUNC(bubble.y); }
            else if (kind == T_DRAGON) { if (!dragonfly_on) continue; x = TRUNC(dragon_x); y = TRUNC(dragon_y); }
            else if (kind == T_FLY) { x = TRUNC(fly.x); y = TRUNC(fly.y); }
            else if (kind == T_LOG) {
                if (log_knock[i] || logs[i].y <= 0 || logs[i].y >= I(140)) continue;
                x = TRUNC(logs[i].x) - 18; y = TRUNC(logs[i].y); w = 3;
            } else if (kind == T_CROC) {
                if (croc.state != 2) continue;
                x = croc_head_x(); y = TRUNC(croc.y) - 4;
            } else if (!boss_target(&x, &y)) continue;
            int dx = x - mx, dy = y - my;
            if (above ? iabs(dx) > 55 : dx * facing < -40) continue;
            int d = dx * dx + dy * dy;
            if (d > reach * reach) continue;
            d *= w;
            if (d < best_d) { best_d = d; best = kind; bx = x; by = y; best_log = i; }
        }
    }
#ifdef PORT
    if (best == T_NONE && touch_mode && !above) { above = 1; goto search; }   /* um botao so: nada na frente, tenta em cima */
#endif
    tongue_on = 1; tongue_timer = 8;
    if (best == T_NONE) {                            /* errou: estica e volta */
        tongue_x = up ? mx : mx + facing * reach * 3 / 5;
        tongue_y = up ? my - reach * 3 / 5 : my - reach * 2 / 5;
        tongue_cooldown = 30;
        return;
    }
    tongue_x = bx; tongue_y = by;
    int air = !grounded;                             /* pegar no ar vale o dobro */
    if (best == T_BUBBLE) {
        static const char *const names[PW_COUNT] = { "SHIELD!", "LONG TONGUE!", "FLY MAGNET!" };
        pw_timer[bubble.type] = bubble.type == PW_SHIELD ? MS(20000) : MS(15000);
        bubble.on = 0; splash(bubble.x, bubble.y, 10); play_sfx(SFX_POWER); run_power = 1;
        show_hint(names[bubble.type], 1400);
    } else if (best == T_DRAGON || best == T_FLY) {
        int dragon = best == T_DRAGON, v = dragon ? 30 : fly_golden ? 50 : 10;
        add_combo(dragon ? 1 : fly_golden ? 2 : 1);
        int m = multiplier() * (air ? 2 : 1), c = air ? 1 : dragon ? 244 : fly_golden ? 251 : 252;
        add_score(v * m); popup(v * m, bx - 8, by - 8, c);
        if (multiplier() > run_max_mult) run_max_mult = multiplier();
        if (air && !seen_air) { seen_air = 1; show_hint("AIR CATCH: DOUBLE POINTS", 1800); }
        tut_caught = 1;
        if (dragon) {
            splash(dragon_x, dragon_y, 14); play_sfx(SFX_COLLECT); slow_motion = 300; dragonfly_on = 0;
        } else {
            splash(fly.x, fly.y, fly_golden ? 14 : 7);
            play_sfx(fly_golden ? SFX_COLLECT : SFX_RARE); tilt_speed = mul(tilt_speed, F(.4));
            if (lives < MAX_LIVES) lives++;
            if (fly_golden && ++run_golden >= 3) unlock(HAT_CROWN);
            if (phase == PH_NORMAL) caught += fly_golden ? 2 : 1;
            new_fly();
        }
    } else if (best == T_LOG) {
        Falling *lg = &logs[best_log];
        if (best_d / 3 < 75 * 75) {                  /* perto: rebate para longe */
            log_knock[best_log] = 1;
            log_vx[best_log] = (TRUNC(lg->x) - 18 < mx ? -1 : 1) * F(4.5); log_vy[best_log] = F(-3);
            add_score(5); popup(5, bx - 5, by - 6, 251); play_sfx(SFX_HIT); shake = 4;
            if (!seen_knock) { seen_knock = 1; show_hint("NICE! YOU KNOCKED THE LOG AWAY", 1600); }
        } else {
            add_score(2); popup(2, bx - 5, by - 6, 245); new_log(best_log, I(-50));
        }
        tongue_cooldown = 20;
    } else if (best == T_CROC) {
        croc.flash = 24; play_sfx(SFX_HIT); shake = 8;
        splash(I(bx), I(by), 10);
        if (croc.boss) {
            add_score(40 * multiplier()); popup(40 * multiplier(), bx - 8, by - 12, 239);
            if (--boss_hp <= 0) { croc.state = 4; croc.vx = 0; boss_defeated(); }
            else { croc.state = 3; croc.vx = -croc.dir * F(3.5); }
        } else {
            add_score(20); popup(20, bx - 8, by - 12, 239);
            croc.state = 3; croc.vx = -croc.dir * F(3.5);
        }
        tongue_cooldown = 12;
    } else {
        splash(I(bx), I(by), 10); hit_boss(); tongue_cooldown = 12;
    }
}

/* Dano: escudo absorve (exceto virar a folha). Devolve 1 se perdeu vida. */
static int hurt(int shake_frames, int splashes, int force) {
    if (tut_step) { tut_hit = 1; shake = 6; splash(frog_x, frog_y, 8); return 0; }
    if (!force && invuln > 0) return 0;
    if (!force && pw_timer[PW_SHIELD]) {
        pw_timer[PW_SHIELD] = 0; invuln = 40; shake = 6;
        splash(frog_x, frog_y - I(10), 12); play_sfx(SFX_RARE);
        return 0;
    }
    combo = 0; combo_timer = 0; slow_motion = 0; dragonfly_on = 0; shake = shake_frames; invuln = 60;
    if (phase == PH_BOSS) boss_hurt = 1;
    splash(frog_x, frog_y, splashes);
    if (--lives <= 0) alive = 0;
    return 1;
}
static void stun_for(int frames) { stun = frames * stun_pct / 100; }

static void update_hazards(fx slope) {
    int normal = phase == PH_NORMAL;
    int fcx = TRUNC(frog_x) + 10, fcy = TRUNC(frog_y) - 10;

    /* garca: marca o alvo, segue o sapo um pouco e mergulha. Chefe: fica presa depois do mergulho */
    if (heron.state == 0) {
        int go_now = heron.boss ? ++heron.timer >= 0 : normal && lvl >= 2 && --next_heron <= 0;
        if (go_now) {
            heron.state = 1; heron.timer = heron.boss ? 54 - 2 * difficulty : 84 - 4 * difficulty;
            heron.x = I(fcx); heron.y = I(-70); play_sfx(SFX_SCREECH);
        }
    } else if (heron.state == 1) {
        if (heron.timer > 30) heron.x += (I(fcx) - heron.x) / 14;
        if (--heron.timer <= 0) heron.state = 2;
    } else if (heron.state == 2) {
        heron.y += heron.boss ? F(10) : F(9);
        int hx = TRUNC(heron.x);
        if (iabs(hx - fcx) < (heron.boss ? 20 : 16) && heron.y >= frog_y - I(24) && heron.y <= frog_y + I(6)) {
            if (hurt(10, 8, 0)) { stun_for(40); play_sfx(SFX_HIT); }
        }
        int py = pad_y_at(heron.x, slope);
        int impact = (hx > 72 && hx < 248 && heron.y >= I(py)) ? py : heron.y >= I(160) ? 160 : 0;
        if (impact) {
            if (impact == py) tilt_speed += mul(heron.x - I(160), F(.04));
            splash(heron.x, I(impact), 10); ripple(heron.x, I(impact + 6)); play_sfx(SFX_PLOP);
            if (heron.boss) { heron.state = 5; heron.timer = 60 - 3 * difficulty; heron.y = I(impact); }
            else heron.state = 3;
        }
    } else if (heron.state == 5) {                   /* chefe: bico preso, vulneravel */
        if (--heron.timer <= 0) heron.state = 3;
    } else {
        heron.y -= F(5);
        if (heron.y < I(-90)) {
            heron.state = 0;
            if (heron.boss && boss_hp <= 0) { heron.boss = 0; }
            else if (heron.boss) heron.timer = -40;
            else next_heron = MS(9000) - difficulty * MS(500) + rnd(MS(5000));
        }
    }

    /* peixe: bolhas de aviso, salta em arco por cima da folha */
    if (fish.state == 0) {
        if (normal && lvl >= 4 && --next_fish <= 0) {
            fish.state = 1; fish.timer = 54; fish.dir = rnd(2) ? 1 : -1; fish.hit_pad = 0;
            fish.x = fish.dir == 1 ? I(40 + rnd(15)) : I(265 + rnd(15)); fish.y = I(152);
        }
    } else if (fish.state == 1) {
        if (fish.timer % 12 == 0) ripple(fish.x, I(156));
        if (--fish.timer <= 0) {
            fish.state = 2; fish.vx = (F(2.0) + rnd(14) * F(.1) + difficulty * F(.08)) * fish.dir; fish.vy = F(-7.2);
            splash(fish.x, I(152), 8); play_sfx(SFX_BLOOP);
        }
    } else {
        fish.x += fish.vx; fish.y += fish.vy; fish.vy += F(.3);
        int x = TRUNC(fish.x), y = TRUNC(fish.y);
        if (iabs(x - fcx) < 14 && iabs(y - fcy) < 14) { if (hurt(8, 8, 0)) { stun_for(20); play_sfx(SFX_HIT); } }
        if (!fish.hit_pad && fish.vy > 0 && x > 80 && x < 240 && y >= pad_y_at(fish.x, slope) - 2) {
            fish.hit_pad = 1; tilt_speed += mul(fish.x - I(160), F(.05)) + fish.dir * F(.4);
            splash(fish.x, fish.y, 8); play_sfx(SFX_PLOP);
        }
        if (fish.y > I(185)) {
            splash(fish.x, I(180), 8); ripple(fish.x, I(180)); fish.state = 0;
            next_fish = MS(8000) - difficulty * MS(300) + rnd(MS(5000));
        }
    }

    /* vento: aviso, depois empurra a folha, o sapo no ar, moscas e troncos */
    if (!wind_timer && !wind_warn && normal && lvl >= 3 && --next_wind <= 0) {
        wind_dir = rnd(2) ? 1 : -1; wind_warn = 75;
        show_hint(wind_dir > 0 ? "WIND >>>" : "<<< WIND", 1200); play_sfx(SFX_WHOOSH);
    }
    if (wind_warn && --wind_warn == 0) wind_timer = 150 + difficulty * 12;
    if (wind_timer) {
        tilt_speed += wind_dir * F(.016);
        if (!grounded) frog_vx += wind_dir * F(.05);
        fly.x += wind_dir * F(.6);
        for (int i = 0; i < log_count; i++) logs[i].x += wind_dir * F(.4);
        if (--wind_timer == 0) next_wind = MS(10000) + rnd(MS(6000));
    }
    if (rain && ticks % 24 == 0) tilt_speed += (rnd(3) - 1) * F(.06);
    if (rain && ticks % 9 == 0) ripple(I(rnd(320)), I(150 + rnd(36)));
}

static void update_croc(void) {
    if (croc.state == 0) {
        if (croc.boss) {
            if (--croc.wait > 0) return;
        } else {
            int chance = 400 - difficulty * 45;
            if (!(phase == PH_NORMAL && lvl >= 3 && rnd(chance < 130 ? 130 : chance) == 0)) return;
            croc.dir = rnd(2) ? 1 : -1;
        }
        croc.state = 1;
        croc.x = croc.dir == 1 ? I(-30 - EDGE) : I(350 + EDGE); croc.y = I(145);
        croc.vx = (F(2.2) + F(.2) * difficulty) * croc.dir;
    } else if (croc.state == 1) {
        croc.x += croc.vx;
        if (croc.dir == 1 ? croc.x >= I(100) : croc.x <= I(220)) {
            croc.state = 2;
            croc.timer = croc.boss ? 40 + (44 - 3 * difficulty) : 40;    /* chefe espera antes do bote */
            if (croc.boss) play_sfx(SFX_GROWL);
        }
        if (rnd(8) == 0) ripple(croc.x, croc.y + I(4));
    } else if (croc.state == 2) {
        if (--croc.timer == 20) {
            fx push = croc.boss ? F(3.5) + F(.15) * difficulty : F(3.5);
            tilt_speed += croc.dir == 1 ? push : -push; shake = 14;
            ripple(I(160), I(142)); splash(I(160), I(142), 14); play_sfx(SFX_HIT);
            if (croc.boss && grounded && iabs(TRUNC(frog_x) + 10 - croc_head_x()) < 24) {   /* mordida */
                if (hurt(14, 10, 0)) stun_for(30);
            }
        }
        if (croc.timer <= 0) { croc.state = 3; croc.vx = -croc.vx; }
    } else if (croc.state == 3) {
        croc.x += croc.vx;
        if (croc.x < I(-40 - EDGE) || croc.x > I(360 + EDGE)) {
            croc.state = 0;
            if (croc.boss) { croc.wait = 50; croc.dir = -croc.dir; }
        }
    } else {                                         /* chefe derrotado: afunda */
        croc.y += F(.8);
        if (ticks % 6 == 0) ripple(croc.x, I(150));
        if (croc.y > I(190)) { croc.state = 0; croc.boss = 0; }
    }
    if (croc.flash > 0) croc.flash--;
}

/* Tartaruga: sobe de um lado e empurra a borda da folha para cima. */
static void update_turtle(void) {
    if (boss_type != BOSS_TURTLE || phase != PH_BOSS) return;
    int x = turtle_x();
    if (turtle.state == 0) {
        if (boss_hp > 0 && --turtle.timer <= 0) { turtle.state = 1; turtle.timer = 50; }
    } else if (turtle.state == 1) {                  /* bolhas de aviso */
        if (turtle.timer % 8 == 0) ripple(I(x), I(152));
        if (--turtle.timer <= 0) { turtle.state = 2; turtle.timer = 150 + difficulty * 8; play_sfx(SFX_GROWL); }
    } else if (turtle.state == 2) {                  /* empurrando: lado dela sobe */
        tilt_speed -= turtle.side * (F(.022) + difficulty * F(.002));
        if (ticks % 10 == 0) splash(I(x), I(150), 2);
        if (--turtle.timer <= 0) { turtle.state = 3; turtle.timer = 40; }
    } else if (turtle.state == 3) {                  /* mergulha e troca de lado */
        if (--turtle.timer <= 0) { turtle.state = 0; turtle.timer = 50; turtle.side = -turtle.side; }
    } else {                                         /* derrotada: afunda */
        if (ticks % 6 == 0) ripple(I(x), I(152));
        if (--turtle.timer <= 0) turtle.state = 5;
    }
}

/* Sapo rival na folhinha da direita: rouba moscas com a lingua. */
static void update_rival(void) {
    if (boss_type != BOSS_RIVAL || phase != PH_BOSS) return;
    if (rival.state == 1) {                          /* esperando a mosca chegar perto */
        int dx = TRUNC(fly.x) - (RIVAL_X - 14), dy = TRUNC(fly.y) - (RIVAL_Y - 8);
        if (--rival.timer <= 0 && dx * dx + dy * dy < 150 * 150) {
            rival.state = 2; rival.timer = 36 - difficulty * 2; rival.tx = TRUNC(fly.x); rival.ty = TRUNC(fly.y);
            play_sfx(SFX_CROAK);
        }
    } else if (rival.state == 2) {                   /* lingua para fora: vulneravel */
        if (--rival.timer == 6) {
            int dx = TRUNC(fly.x) - rival.tx, dy = TRUNC(fly.y) - rival.ty;
            if (dx * dx + dy * dy < 30 * 30) {
                splash(fly.x, fly.y, 6); new_fly(); rival.steals++;
                show_hint("RIVAL STOLE YOUR FLY!", 1200);
                combo = 0;
            }
        }
        if (rival.timer <= 0) { rival.state = 1; rival.timer = 70 - difficulty * 4 + rnd(40); }
    } else if (rival.state == 3) {                   /* tonto */
        if (--rival.timer <= 0) { rival.state = 1; rival.timer = 50; }
    } else if (rival.state == 4) {                   /* caiu na agua */
        if (--rival.timer <= 0) rival.state = 5;
    }
}

static void update_logs(fx slope) {
    /* inicio suave: na fase 1 os troncos comecam devagar e aceleram em 30 s */
    fx ease = mode == MODE_STAGES && stage == 1 ? F(.6) + (stage_time < 1800 ? stage_time : 1800) * F(.4) / 1800 : I(1);
    fx fall = mul(slow_motion > 0 ? F(.35) : I(1), ease);
    for (int i = 0; i < log_count; i++) {
        Falling *lg = &logs[i];
        if (log_knock[i]) {                          /* rebatido: voa para longe, sem dano */
            lg->x += log_vx[i]; lg->y += log_vy[i]; log_vy[i] += F(.25);
            if (lg->y > I(185) || lg->x < I(-40) || lg->x > I(380)) {
                if (lg->y > I(150)) { splash(lg->x, I(180), 8); ripple(lg->x, I(180)); play_sfx(SFX_PLOP); }
                new_log(i, -I(40 + rnd(60)));
            }
            continue;
        }
        lg->y += mul(lg->speed, fall);
        int log_pad_y = pad_y_at(lg->x, slope);
        if (lg->y >= frog_y - I(15) && lg->y <= frog_y &&
            frog_x >= lg->x - I(51) && frog_x <= lg->x + I(14)) {
            if (hurt(12, 10, 0)) stun_for(90 + difficulty * 8);
            new_log(i, -I(40 + rnd(60))); play_sfx(SFX_HIT);
            continue;
        }
        if (!log_passed[i] && lg->y > frog_y) {     /* por um triz */
            log_passed[i] = 1;
            if (invuln == 0 && frog_x >= lg->x - I(66) && frog_x <= lg->x + I(29)) {
                int v = 5 * multiplier();
                add_score(v); popup(v, TRUNC(frog_x) + 12, TRUNC(frog_y) - 30, 1); play_sfx(SFX_WHOOSH);
                if (!seen_near) { seen_near = 1; show_hint("NEAR MISS! BONUS", 1400); }
                if (++run_near >= 5) unlock(HAT_BAND);
            }
        }
        if (lg->y >= I(log_pad_y - 4) && lg->y <= I(log_pad_y + 4) && lg->x >= I(95) && lg->x <= I(225)) {
            tilt_speed += mul(lg->x - I(160), F(.05));
            splash(lg->x - I(18), I(log_pad_y), 6);
            new_log(i, -I(40 + rnd(60))); lg->speed += F(.25); play_sfx(SFX_HIT);
            continue;
        }
        if (lg->y > I(185)) {
            splash(lg->x, I(180), 8); ripple(lg->x, I(180)); new_log(i, -I(40 + rnd(60))); play_sfx(SFX_PLOP);
        }
    }
}

/* --- tutorial --- */
static void end_tutorial(void) {
    tut_step = 0; tutorial_done = 1; save.pad[0] = 1; save_all();
    phase_timer = MS(1600); new_fly();
    for (int i = 0; i < log_count; i++) { new_log(i, I(-90 - i * 120)); logs[i].speed = F(2.8); }
}
static void tut_next(void) { tut_step++; tut_timer = tut_flag = tut_caught = tut_hit = 0; play_sfx(SFX_RARE); }
static void place_tut_log(void) {
    new_log(0, I(-40)); logs[0].x = frog_x + I(28); logs[0].speed = F(1.5); tut_log_y = logs[0].y;
}
static void update_tutorial(fx slope) {
    int fc = TRUNC(frog_x) + 10;
    tut_timer++;
    switch (tut_step) {
    case 1: case 3:                                  /* pular para a direita / esquerda */
        if (!grounded && jump_dir == (tut_step == 1 ? 1 : -1)) tut_flag = 1;
        if (tut_flag && grounded && !landing) tut_next();
        break;
    case 2:                                          /* ver a folha inclinar */
        if (tut_timer > 170) tut_next();
        break;
    case 4: case 5:                                  /* pegar a mosca: na frente e depois em cima */
        if (tut_caught) {
            if (tut_flag == 0) { tut_flag = 1; tut_timer = 0; }
            if (tut_timer > 30) {
                tut_next();
#ifdef PORT
                if (touch_mode && tut_step == 5) tut_step = 6;       /* no toque nao ha botao de mirar para cima */
#endif
                if (tut_step == 6) place_tut_log();
            }
            break;
        }
        fly_golden = 0;
        fly.x = I(tut_step == 4 ? fc + 50 * facing : fc) + fsin(tut_timer * F(.08)) * 6;
        fly.y = I(tut_step == 4 ? 100 : 62) + fsin(tut_timer * F(.13)) * 3;
        break;
    case 6:                                          /* desviar do tronco olhando a sombra */
        if (tut_timer < 20) { logs[0].y = I(-40); break; }
        update_logs(slope);
        if (logs[0].y < tut_log_y - I(20)) {         /* o tronco sumiu e reapareceu */
            if (tut_hit && ++tut_fails < 3) { tut_hit = 0; tut_flag = 1; tut_timer = 0; place_tut_log(); }
            else tut_next();
        }
        tut_log_y = logs[0].y;
        break;
    default:                                         /* pronto */
        if (tut_timer > 150) end_tutorial();
    }
}

static void update_game(void) {
    if (ticks < start_unlock) { tilt = mul(tilt, F(.95)); tilt_speed = 0; return; }

    if (phase == PH_INTRO && !tut_step && --phase_timer <= 0) phase = PH_NORMAL;
    if (phase == PH_CLEAR) {
        if (--phase_timer <= 13 && fade_state == 0) fade_level = 13 - (phase_timer < 0 ? 0 : phase_timer);
        if (phase_timer <= 0 && fade_state == 0) {
            if (mode == MODE_ENDLESS) {
                endless_look_timer = MS(45000); phase = PH_NORMAL;
                apply_look((look + 1) % LOOK_COUNT);
            } else begin_stage(stage + 1);
            frog_x = I(160); frog_vx = frog_vy = 0; grounded = 1; tilt = I(3); tilt_speed = 0; stun = 0;
            fade_state = 2; fade_level = 13;
            return;
        }
    }
    /* chefe derrotado: espera a animacao e entao fecha a fase */
    if (phase == PH_BOSS && boss_hp <= 0 && --phase_timer <= 0) stage_clear();
    int active = phase == PH_NORMAL || phase == PH_BOSS;
    if (active) stage_time++;
    if (mode == MODE_ENDLESS && phase == PH_NORMAL) {
        endless_time++; endless_levels();
        if (--endless_look_timer <= 0) { phase = PH_CLEAR; phase_timer = 90; clear_bonus = 0; }
    }

    fx min_log = F(2.8) + F(.3) * difficulty, min_fly = I(2) + F(.25) * difficulty;
    if (!tut_step) for (int i = 0; i < log_count; i++) if (logs[i].speed < min_log) logs[i].speed = min_log;
    if (iabs(fly.speed) < min_fly) fly.speed = fly.speed < 0 ? -min_fly : min_fly;

    /* vitoria-regia: mola + amortecimento; o peso depende do sapo */
    fx balance = grounded ? mul(frog_x - I(160), balance_w) : 0;
    tilt_speed += mul(balance - tilt, F(.032));
    tilt += tilt_speed;
    tilt_speed = mul(tilt_speed, F(.9));
    if (tilt > I(12)) tilt = I(12);
    if (tilt < I(-12)) tilt = I(-12);
    if (tut_step && iabs(tilt) > I(9)) tilt = tilt > 0 ? I(9) : I(-9);   /* no tutorial a folha nao vira */
    fx slope = mul(tilt, F(.06));
    int pad_y = pad_y_at(frog_x, slope);

    if (!grounded) {
        /* pulo variavel: segurando a direcao do pulo sobe mais; soltar corta a subida */
        int hold = keys_now & (jump_dir < 0 ? KEY_LEFT : KEY_RIGHT);
        fx g = stun || frog_vy >= 0 ? F(.62) : hold ? F(.50) : F(.95);
        if (!stun) {                                 /* controle no ar */
            if (keys_now & KEY_LEFT) frog_vx -= F(.06);
            if (keys_now & KEY_RIGHT) frog_vx += F(.06);
            if (frog_vx > F(2.4)) frog_vx = F(2.4);
            if (frog_vx < F(-2.4)) frog_vx = F(-2.4);
        }
        frog_vy += g; frog_x += frog_vx; frog_y += frog_vy;
        if (frog_vy > 0 && frog_y >= I(pad_y)) {
            frog_y = I(pad_y); grounded = 1; frog_vx = frog_vy = 0; landing = 5;
            tilt_speed += mul(frog_x - I(160), F(.02));
            splash(frog_x, frog_y, 6); ripple(frog_x, frog_y + I(8));
            if (jump_buffer > 0) { jump_buffer = 0; jump(buffer_dir); }
        }
    } else {
        frog_y = I(pad_y); frog_x += mul(tilt, rain ? F(.06) : F(.04));
    }
    if (jump_buffer > 0) jump_buffer--;
    if (stun > 0) stun--;
    if (invuln > 0) invuln--;
    if (landing > 0) landing--;
    if (tongue_on && --tongue_timer <= 0) tongue_on = 0;
    if (tongue_cooldown > 0) tongue_cooldown--;
    if (frog_x < I(110)) frog_x = I(110);
    if (frog_x > I(210)) frog_x = I(210);

    /* mosca (dourada e mais rapida as vezes; o ima puxa para perto do sapo) */
    fly_time += F(.15);
    fly.x += fly_golden ? mul(fly.speed, F(1.6)) : fly.speed;
    fly.y += mul(fsin(fly_time), fly_golden ? F(1.1) : F(.6));
    if (pw_timer[PW_MAGNET]) {
        fly.x += frog_x + I(10) > fly.x ? F(1.0) : -F(1.0);
        fly.y += I(80) > fly.y ? F(.4) : -F(.4);
    }
    if ((fly.x < I(10) && fly.speed < 0) || (fly.x > I(310) && fly.speed > 0)) fly.speed = -fly.speed;
    if (fly.y < I(12)) fly.y = I(12);
    if (fly.y > I(110)) fly.y = I(110);

    if (active && !dragonfly_on && --next_dragonfly <= 0) {
        dragonfly_on = 1;
        next_dragonfly = MS(14000) + rnd(MS(8000)) - difficulty * MS(500);
        int from_left = rnd(2);
        dragon_x = from_left ? I(-20 - EDGE) : I(340 + EDGE); dragon_vx = from_left ? F(3.8) : F(-3.8);
        dragon_y = I(15 + rnd(30));
        if (!seen_dragonfly) { seen_dragonfly = 1; show_hint("DRAGONFLY: 30 POINTS + SLOW MOTION", 2800); }
    }
    if (dragonfly_on) {
        dragon_time += F(.25); dragon_x += dragon_vx; dragon_y += mul(fsin(dragon_time), F(2.5));
        if (dragon_x < I(-40 - EDGE) || dragon_x > I(360 + EDGE)) dragonfly_on = 0;
    }
    if (slow_motion > 0) slow_motion--;

    /* bolha de power-up: cai devagar balancando */
    if (!bubble.on && active && --next_bubble <= 0) {
        bubble.on = 1; bubble.type = rnd(PW_COUNT); bubble.x = I(70 + rnd(180)); bubble.y = I(-10); bubble.t = 0;
        next_bubble = MS(14000) + rnd(MS(10000));
        if (!seen_power) { seen_power = 1; show_hint("GRAB THE BUBBLE WITH YOUR TONGUE", 2400); }
    }
    if (tut_step) update_tutorial(mul(tilt, F(.06)));
    if (bubble.on) {
        bubble.t += F(.07); bubble.y += F(.45); bubble.x += mul(fsin(bubble.t), F(.7));
        if (bubble.y > I(135)) { bubble.on = 0; splash(bubble.x, bubble.y, 6); }
    }

    if (active) {
        update_logs(slope);
        if (!seen_balance && iabs(tilt) >= I(8)) { seen_balance = 1; show_hint("KEEP THE LILY PAD BALANCED", 2200); }
    }

    /* quase virando: bipe e tremida antes de virar de vez */
    if (grounded && phase != PH_CLEAR && iabs(tilt) >= F(9.5)) {
        if (!flip_alert) { flip_alert = 1; play_sfx(SFX_WARN); if (shake < 4) shake = 4; }
    } else if (iabs(tilt) < I(7)) flip_alert = 0;

    if (phase != PH_CLEAR && grounded && iabs(tilt) >= F(11.5)) {        /* virou a folha */
        hurt(18, 16, 1); play_sfx(SFX_PLOP);
        if (lives > 0) {
            tilt = tilt_speed = 0; frog_x = I(150); frog_y = I(127); frog_vx = frog_vy = 0;
            stun = 50; for (int i = 0; i < log_count; i++) new_log(i, I(-60 - i * 60));
        }
    }

    if (phase != PH_CLEAR) { update_croc(); update_hazards(slope); update_turtle(); update_rival(); }

    for (int i = 0; i < PW_COUNT; i++) if (pw_timer[i] > 0) pw_timer[i]--;
    if (combo_timer > 0 && --combo_timer == 0) combo = 0;
    if (combo_flash > 0) combo_flash--;
    if (boss_flash > 0) boss_flash--;
    if (mode == MODE_STAGES && phase == PH_NORMAL && caught >= goal) start_boss();
    if (lives <= 0) set_buzz(0);
}

/* --- entrada --- */
static void next_hat(void) {
    for (int i = 1; i <= HAT_COUNT; i++) {
        int h = (save.hat + i) % HAT_COUNT;
        if (h == HAT_NONE || save.unlocked & (1 << h)) { save.hat = h; save_all(); return; }
    }
}
static void press(int k) {
    if (fade_state == 1) return;
    if (state == ABOUT) { go(MENU); return; }
    if (state == CHALLENGES) {
        if (k & KEY_START) { tutorial_done = 0; mode = MODE_STAGES; go(PLAYING); }   /* rever o tutorial */
        else go(k & KEY_SELECT ? ABOUT : MENU);
        return;
    }
    if (k & KEY_R) music_paused = !music_paused;
    if (k & KEY_L) sfx_paused = !sfx_paused;
    int ok = k & (KEY_A | KEY_B | KEY_START);
    if (state == MENU) {
        if (k & (KEY_UP | KEY_DOWN)) frog_color ^= 1;
        else if (k & (KEY_LEFT | KEY_RIGHT)) mode ^= 1;
        else if (k & KEY_SELECT) go(CHALLENGES);
        else if ((k & KEY_B) && save.unlocked) next_hat();
        else if (ok) { seed ^= ticks * 2654435761u; go(PLAYING); }
    } else if (state == PLAYING) {
        if (alive != 1 || fade_state) return;
        if ((k & KEY_SELECT) && tut_step && !paused) { end_tutorial(); return; }
        if (k & KEY_START) { paused = !paused; set_buzz(!paused); return; }
        if (paused || ticks < start_unlock) return;
        int dir = k & KEY_LEFT ? -1 : k & KEY_RIGHT ? 1 : 0;
        if (dir) {
            if (grounded) jump(dir);
            else { jump_buffer = 8; buffer_dir = dir; }      /* apertou um pouco antes de pousar */
        }
        if (k & (KEY_A | KEY_B)) use_tongue(keys_now & KEY_UP);
    } else if (ticks >= over_unlock) {
        if (state == GAME_OVER) { if (ok) go(MENU); return; }
        if (k & KEY_UP) cursor_row = (cursor_row + 3) & 3;
        if (k & KEY_DOWN) cursor_row = (cursor_row + 1) & 3;
        if (k & KEY_LEFT) cursor_col = cursor_col ? cursor_col - 1 : 6;
        if (k & KEY_RIGHT) cursor_col = cursor_col == 6 ? 0 : cursor_col + 1;
        char c = keyboard[cursor_row][cursor_col];
        if ((k & KEY_B) || ((k & (KEY_A | KEY_START)) && c == '<')) {
            if (initial_index > 0) initials[--initial_index] = ' ';
        } else if (k & (KEY_A | KEY_START) && initial_index < 3) {
            initials[initial_index++] = c;
            if (initial_index == 3) { confirm_score(); go(MENU); }
        }
    }
}
#ifndef PORT
#define KEYINPUT REG16(0x130)
#endif
static void read_keys(void) {           /* reproduz a repeticao de tecla do Windows */
    static int previous, held;
    int now = ~KEYINPUT & 0x3FF, k = now & ~previous;
    held = now == previous ? held + 1 : 0;
    previous = now; keys_now = now;
    int repeat = state == PLAYING ? KEY_LEFT | KEY_RIGHT | KEY_A | KEY_B
               : state == NEW_HIGH_SCORE ? KEY_LEFT | KEY_RIGHT | KEY_UP | KEY_DOWN : 0;
    if (held >= 18 && held % (state == PLAYING ? 2 : 6) == 0) k |= now & repeat;
    if (k) press(k);
}
static void step(void) {
    ticks++;
    read_keys();
    if (state == PLAYING && !paused) {
        update_game(); update_effects();
        if (alive == 0) round_over();
    } else if (state == PLAYING) {      /* pausa: congela os cronometros */
        start_unlock++; tutorial_start++; hint_until++;
    }
    if (highlight > 0 && state == MENU) highlight--;
    if (fade_state == 1 && ++fade_level >= 13) {
        state = pending_state; fade_state = 2;
        if (state == PLAYING) reset_round();
        else { set_look(LOOK_NIGHT); set_music(0); if (state == MENU) set_buzz(1); }
    } else if (fade_state == 2 && --fade_level <= 0) fade_state = 0;
}

static int number(char *s, int v, int digits) {
    while ((digits < 5 && v >= 10000) || (digits < 4 && v >= 1000) || (digits < 3 && v >= 100) || (digits < 2 && v >= 10)) digits++;
    s[digits] = 0;
    int n = digits;
    while (digits--) { s[digits] = '0' + v % 10; v /= 10; }
    return n;
}
static int cat(char *s, const char *t) { int n = 0; while (s[n]) n++; while (*t) s[n++] = *t++; s[n] = 0; return n; }
static void frame(int x1, int y1, int x2, int y2, int border, int inside) {
    fill(x1 + 1, y1 + 1, x2, y2, inside);
    line(x1 + 4, y1, x2 - 4, y1, border); line(x1 + 4, y2, x2 - 4, y2, border);
    line(x1, y1 + 4, x1, y2 - 4, border); line(x2, y1 + 4, x2, y2 - 4, border);
    line(x1, y1 + 4, x1 + 4, y1, border); line(x2 - 4, y1, x2, y1 + 4, border);
    line(x1, y2 - 4, x1 + 4, y2, border); line(x2 - 4, y2, x2, y2 - 4, border);
}

static const u8 pw_color[PW_COUNT] = { 133, 249, 239 };
static const char pw_letter[PW_COUNT][2] = { "S", "T", "M" };

static void draw_hud(void) {
    static const u8 heart[6] = { 0x36, 0x7F, 0x7F, 0x3E, 0x1C, 0x08 };
    char s[16];
    fill(0, WORLD_BOTTOM, SCREEN_W, SCREEN_H, 0);
    for (int i = 0; i < MAX_LIVES; i++)
        for (int r = 0; r < 6; r++)
            for (int b = 0; b < 7; b++) if (heart[r] >> b & 1) pixel(4 + i * 9 + b, 148 + r, i < lives ? 252 : 2);
    if (phase == PH_BOSS) {
        text(52, 147, "BOSS", 239);
        for (int i = 0; i < boss_hp; i++) fill(78 + i * 6, 148, 82 + i * 6, 153, 239);
    } else if (mode == MODE_ENDLESS) {
        s[0] = 'L'; s[1] = 'V'; number(s + 2, lvl, 1);
        text(52, 147, s, 252);
    } else {
        s[0] = 'S'; s[1] = 0; number(s + 1, stage, 1); cat(s, " ");
        int n = 0; while (s[n]) n++;
        number(s + n, caught > goal ? goal : caught, 1); cat(s, "/");
        n = 0; while (s[n]) n++;
        number(s + n, goal, 1);
        text(52, 147, s, 252);
    }
    int x = 112;
    for (int i = 0; i < PW_COUNT; i++) if (pw_timer[i] > 0) {
        if (!(pw_timer[i] < MS(2500) && (ticks / 6) & 1)) text(x, 147, pw_letter[i], pw_color[i]);
        x += 8;
    }
    if (slow_motion > 0 && (slow_motion / 10) % 2 == 0) text(x, 147, "Z", 244);
    if (multiplier() > 1) {
        s[0] = 'X'; s[1] = '0' + multiplier(); s[2] = 0;
        text(150, 147, s, combo_flash && (combo_flash / 4) & 1 ? 1 : 251);
    }
    text(172, 147, "SC", 252); number(s, score, 3); text(188, 147, s, 252);
    if (!tongue_cooldown) { line(228, 146, 231, 149, 252); line(231, 149, 229, 149, 252); line(229, 149, 233, 153, 252); }
}

/* Nivel de bolha no topo: mostra a inclinacao da folha. */
static void draw_level(void) {
    int p = 120 + tilt * 28 / I(12);
    int danger = iabs(tilt) >= I(9), c = iabs(tilt) < I(6) ? 252 : !danger ? 251 : (ticks >> 2) & 1 ? 239 : 1;
    fill(88, 0, 153, 5, 0);
    line(91, 2, 149, 2, 2);
    line(120, 0, 120, 4, 245); line(91, 1, 91, 3, 239); line(149, 1, 149, 3, 239);
    fill(p - 2, 0, p + 3, 5, c);
}

static void draw_insect(int x, int y, int body, int c, int flap) {   /* 1:1, para continuar visivel */
    if (body) line(x - 5, y, x + 5, y, c);
    else { fill(x - 1, y - 1, x + 2, y + 2, c); }
    for (int s = -1; s <= 1; s += 2) {
        if (flap) { line(x + s, y - 1, x + 4 * s, y - 4, 1); line(x + 2 * s, y - 1, x + 4 * s, y - 3, 1); }
        else { line(x + 2 * s, y - 1, x + 5 * s, y - 2, 1); line(x + 2 * s, y, x + 5 * s, y - 1, 1); }
        if (body) line(x + s, y + 1, x + 4 * s, y + (flap ? 4 : 2), 1);
    }
}

static void draw_heron(int x, int y, int big, int flash) {   /* mundo; (x,y) = ponta do bico */
    int k = big ? 3 : 2;                             /* escala em meios */
#define HX(v) (x + (v) * k / 2)
#define HY(v) (y + (v) * k / 2)
    int body = flash ? 239 : big ? 2 : 1, white = flash ? 239 : 1;
    int bx[3] = { HX(-3), HX(3), x }, by[3] = { HY(-14), HY(-14), y };
    int hx[4] = { HX(-6), HX(6), HX(5), HX(-5) }, hy[4] = { HY(-23), HY(-23), HY(-13), HY(-13) };
    int wx[4] = { HX(-16), HX(16), HX(11), HX(-11) }, wy[4] = { HY(-74), HY(-74), HY(-52), HY(-52) };
    int tx[3] = { HX(-16), HX(-22), HX(-10) }, ty[3] = { HY(-74), HY(-66), HY(-66) };
    poly_w(wx, wy, 4, body);
    poly_w(tx, ty, 3, big ? 0 : 2);
    for (int i = -1; i <= (big ? 2 : 1); i++) line(W(x) + i, W(HY(-52)), W(x) + i, W(HY(-22)), white);
    poly_w(hx, hy, 4, white);
    poly_w(bx, by, 3, 251);
    pixel(W(HX(2)), W(HY(-19)), 0);
#undef HX
#undef HY
}
static void draw_fish(int x, int y, int dir) {
    int bx[4] = { x - 8, x, x + 8, x }, by[4] = { y, y - 4, y, y + 4 };
    int tx[3] = { x - 7 * dir, x - 13 * dir, x - 13 * dir }, ty[3] = { y, y - 5, y + 5 };
    poly_w(tx, ty, 3, 236);
    poly_w(bx, by, 4, 235);
    pixel(W(x + 4 * dir), W(y - 1), 0);
}
static void draw_turtle(void) {
    if (turtle.state == 0 || turtle.state == 5) return;
    int x = turtle_x(), s = turtle.side, f = boss_flash && (boss_flash >> 1) & 1;
    int rise = turtle.state == 1 ? 6 - turtle.timer / 10 : turtle.state == 2 ? 10 : turtle.state == 3 ? turtle.timer / 4 : turtle.timer / 6;
    if (rise < 0) rise = 0;
    int y = 156 - rise;
    int sx[6] = { x - 24, x - 18, x - 6, x + 6, x + 18, x + 24 }, sy[6] = { y + 6, y - 6, y - 10, y - 10, y - 6, y + 6 };
    poly_w(sx, sy, 6, f ? 1 : 206);
    line_w(x - 12, y - 7, x - 12, y + 4, 204); line_w(x + 12, y - 7, x + 12, y + 4, 204); line_w(x - 18, y - 1, x + 18, y - 1, 204);
    if (turtle.state == 2) {                         /* cabeca para fora: alvo */
        int hx[4] = { x + s * 20, x + s * 34, x + s * 34, x + s * 20 }, hy[4] = { y - 4, y - 8, y + 2, y + 2 };
        poly_w(hx, hy, 4, f ? 1 : 207);
        pixel(W(x + s * 30), W(y - 4), 0);
    }
}
static void draw_rival(void) {
    if (rival.state == 0 || rival.state == 5) return;
    int f = boss_flash && (boss_flash >> 1) & 1;
    int cx = (RIVAL_X - 10) * 4, cy = (RIVAL_Y - 14) * 4;
    if (rival.state == 4) cy += (50 - rival.timer) * 6;          /* caindo na agua */
    if (f) draw_shape(frog_idle, cx, cy, -150, 150, 0, 1);
    else draw_frog_ex(!frog_color, HAT_NONE, cx, cy, 150, 150, -1, rival.state == 4, -1, 0);
    if (rival.state == 2) {
        int mx = Q(cx - 34), my = Q(cy - 20);
        int t = rival.timer, len = t > 24 ? 36 - t : t > 6 ? 12 : t * 2;
        if (len > 12) len = 12;
        int ex = mx + (W(rival.tx) - mx) * len / 12, ey = my + (W(rival.ty) - my) * len / 12;
        for (int i = 0; i <= 1; i++) line(mx, my + i, ex, ey + i, 226);
    }
    if (rival.state == 3) text(Q(cx) - 6, Q(cy) - 34, "*", 251);
}
static void draw_bubble(int x, int y, int type) {   /* tela */
    static const s8 ox[8] = { -3, 3, 7, 7, 3, -3, -7, -7 }, oy[8] = { -7, -7, -3, 3, 7, 7, 3, -3 };
    int px[8], py[8];
    for (int i = 0; i < 8; i++) { px[i] = x + ox[i]; py[i] = y + oy[i]; }
    polygon(px, py, 8, pw_color[type]);
    line(x - 4, y - 5, x - 1, y - 6, 1);
    text(x - 2, y - 3, pw_letter[type], 0);
}
static void draw_fireflies(void) {
    for (int i = -(EDGE / 52); i < 6 + EDGE / 52; i++) {
        fx t = ticks * F(.02) + I(i * 7);
        int x = 30 + i * 52 + TRUNC(fsin(t) * 26), y = 45 + (i * 23) % 60 + TRUNC(fsin(t * 2 + I(i)) * 12);
        int on = (ticks + i * 37) % 100;
        if (on > 60) continue;
        int sx = W(x), sy = W(y);
        pixel(sx, sy, 251);
        if (on > 10 && on < 50) { pixel(sx - 1, sy, 233); pixel(sx + 1, sy, 233); pixel(sx, sy - 1, 233); pixel(sx, sy + 1, 233); }
    }
}

static void draw_banner(const char *a, const char *b, int y, int border) {
    int wa = text_width(a), wb = b ? text_width(b) : 0, w = wa > wb ? wa : wb, x = (SCREEN_W - w) / 2;
    frame(x - 7, y, x + w + 6, y + (b ? 26 : 14), border, 240);
    text((SCREEN_W - wa) / 2, y + 4, a, border);
    if (b) text((SCREEN_W - wb) / 2, y + 15, b, 245);
}

/* Para onde o sapo olha: o perigo mais urgente, senao a mosca. */
static void frog_gaze(int *gx, int *gy) {
    int fx_ = TRUNC(frog_x) + 10, fy_ = TRUNC(frog_y) - 20, tx = TRUNC(fly.x), ty = TRUNC(fly.y), best = 0x7FFFFFFF;
    for (int i = 0; i < log_count; i++) if (!log_knock[i] && logs[i].y > I(-20) && logs[i].y < frog_y) {
        int d = TRUNC(frog_y - logs[i].y);
        if (d < best) { best = d; tx = TRUNC(logs[i].x) - 18; ty = TRUNC(logs[i].y); }
    }
    if (heron.state == 1 || heron.state == 2) { tx = TRUNC(heron.x); ty = heron.state == 1 ? 0 : TRUNC(heron.y); }
    if (fish.state == 2) { tx = TRUNC(fish.x); ty = TRUNC(fish.y); }
    if (croc.state == 1 || croc.state == 2) { tx = croc_head_x(); ty = 145; }
    int dx = tx - fx_, dy = ty - fy_;
    *gx = iabs(dx) > 12 ? sgn(dx) : 0;
    *gy = iabs(dy) > 20 ? sgn(dy) : 0;
}

static void draw_tutorial(void) {
    static const char *const top[8] = { "", "PRESS RIGHT TO JUMP", "YOUR WEIGHT TILTS THE PAD!", "NOW JUMP LEFT TO BALANCE",
        "PRESS A TO CATCH THE FLY", "HOLD UP + A TO AIM UP", "A LOG IS FALLING!", "WELL DONE! YOU'RE READY" };
    static const char *const sub[8] = { "", "SELECT: SKIP TUTORIAL", "WATCH THE BAR AT THE TOP", "DON'T LET THE PAD FLIP",
        "FLIES GIVE POINTS AND HEARTS", "YOUR TONGUE CANNOT REACH FAR AWAY", "THE SHADOW SHOWS WHERE IT LANDS", "" };
    const char *b = sub[tut_step];
    char goal_text[32];
    if (tut_step == 6 && (tut_hit || tut_flag)) b = "OUCH! JUMP AWAY FROM THE SHADOW";
    if (tut_step == 7) {
        goal_text[0] = 0;
        if (mode == MODE_ENDLESS) cat(goal_text, "NOW SURVIVE AS LONG AS YOU CAN");
        else { cat(goal_text, "CATCH "); number(goal_text + 6, goal, 1); cat(goal_text, " FLIES TO MEET THE BOSS"); }
        b = goal_text;
    }
    if ((tut_step == 4 || tut_step == 5) && tut_caught) b = "GREAT!";
    draw_banner(top[tut_step], b, 16, 252);
    int blink = (ticks >> 3) & 1, fx_ = W(TRUNC(frog_x) + 10), fy_ = W(TRUNC(frog_y) - 14);
    if (tut_step == 1 && grounded && blink) text(fx_ + 22, fy_, ">", 251);
    if (tut_step == 3 && grounded && blink) text(fx_ - 30, fy_, "<", 251);
    if (tut_step == 2 && blink) {                    /* seta para a barra de nivel */
        line(120, 7, 116, 11, 251); line(120, 7, 124, 11, 251); line(120, 7, 120, 14, 251); line(121, 7, 121, 14, 251);
    }
    if ((tut_step == 4 || tut_step == 5) && !tut_caught && blink) {   /* cantos em volta da mosca */
        int x = W(TRUNC(fly.x)), y = W(TRUNC(fly.y));
        for (int sx = -1; sx <= 1; sx += 2) for (int sy = -1; sy <= 1; sy += 2) {
            line(x + 8 * sx, y + 8 * sy, x + 4 * sx, y + 8 * sy, 251);
            line(x + 8 * sx, y + 8 * sy, x + 8 * sx, y + 4 * sy, 251);
        }
    }
}

static void draw_game(void) {
    static const s8 ex[8] = { 0, 65, 90, 65, 0, -65, -90, -65 }, ey[8] = { -22, -20, 0, 20, 22, 20, 0, -20 };
    clip_bottom = WORLD_BOTTOM;
    dma_copy(draw_page, background_game, WORLD_BOTTOM * SCREEN_W / 4);
    fx slope = mul(tilt, F(.06));
    if (look >= LOOK_DUSK) draw_fireflies();
    if (rain) for (int i = 0; i < 28 + EDGE / 6; i++) {
        int x = (i * 73 + ticks) % (330 + 2 * EDGE) - 5 - EDGE, y = (i * 41 + ticks * 5) % 190;
        line_w(x, y, x - 1, y + 5, 133);
    }
    if (wind_timer) for (int i = 0; i < 7; i++) {
        int span = 380 + 2 * EDGE, x = ((i * 97 + ticks * 7 * wind_dir) % span + span) % span - 30 - EDGE, y = 18 + i * 15;
        line_w(x, y, x + 20, y, 132);
    }
    int ry = 147 + TRUNC(tilt_speed * 3);
    line_w(65, ry + 12, 255, ry + 12, 244); line_w(75, ry + 14, 245, ry + 14, 244);
    draw_rival();
    draw_turtle();
    int danger = iabs(tilt) >= I(8) && (ticks >> 2) & 1 ? sgn(tilt) : 0;
    draw_pad(160, 142, ex, ey, slope, 6, danger);

    int sx = FQ(frog_x) + 40, sy = FQ(frog_y + mul(frog_x - I(160), slope) / 2) - 16;
    int kx = 230, ky = 230;                          /* 0.90 em 8.8 */
    if (!grounded) { kx = 215; ky = 251; }
    else if (landing) { kx += landing * 26 / 5; ky -= landing * 36 / 5; }
    if (!(invuln > 0 && (invuln >> 2) & 1)) {
        int gx, gy; frog_gaze(&gx, &gy);
        draw_frog_ex(frog_color, save.hat, sx, sy, kx, ky, facing, !grounded, gx, gy);
    }
    if (pw_timer[PW_SHIELD] && !(pw_timer[PW_SHIELD] < MS(2500) && (ticks / 6) & 1)) {
        static const s8 ox[8] = { -6, 6, 14, 14, 6, -6, -14, -14 }, oy[8] = { -16, -16, -8, 6, 14, 14, 6, -8 };
        int cx = Q(sx), cy = Q(sy) - 6;
        for (int i = 0; i < 8; i++) { int j = (i + 1) & 7; line(cx + ox[i], cy + oy[i], cx + ox[j], cy + oy[j], 133); }
    }

    /* sombra dos troncos que vao cair (por cima do sapo, para ver o perigo) */
    for (int i = 0; i < log_count; i++) if (!log_knock[i] && logs[i].y > I(-45) && logs[i].y < frog_y - I(24) && (!tut_step || tut_step == 6)) {
        int xc = TRUNC(logs[i].x) - 18, w = 8 + (TRUNC(logs[i].y) + 100) / 9;
        if (w > 24) w = 24;
        if (w < 8) w = 8;
        int py = xc > 72 && xc < 248 ? pad_y_at(I(xc), slope) : 152;
        int sx = W(xc), sy = W(py), sw = W(w);           /* elipse escura no ponto de queda */
        line(sx - sw, sy, sx + sw, sy, 0); line(sx - sw + 2, sy - 1, sx + sw - 2, sy - 1, 0);
        line(sx - sw + 2, sy + 1, sx + sw - 2, sy + 1, 0); line(sx - sw / 2, sy - 2, sx + sw / 2, sy - 2, 0);
        if (logs[i].y < 0) {                         /* ainda fora da tela: seta no topo */
            int x = W(xc);
            line(x - 3, 7, x, 10, 235); line(x + 3, 7, x, 10, 235); line(x - 3, 8, x, 11, 235); line(x + 3, 8, x, 11, 235);
        }
    }

    if (stun > 0) for (int i = 0; i < 2; i++) {
        fx a = stun * F(.35) + i * PI;
        int x = Q(sx + FQ(fsin(a + PI / 2) * 14)), y = Q(sy - 136 + FQ(fsin(a * 2) * 4));
        fill(x - 1, y, x + 2, y + 1, 251); fill(x, y - 1, x + 1, y + 2, 251);
    }
    if (tongue_on) {                                 /* estica em 4 quadros e recolhe */
        int f = 9 - tongue_timer < tongue_timer ? 9 - tongue_timer : tongue_timer;
        if (f > 4) f = 4;
        int x = Q(sx + 50 * facing), y = Q(sy - 29);
        int ex2 = x + (W(tongue_x) - x) * f / 4, ey2 = y + (W(tongue_y) - y) * f / 4;
        int c = pw_timer[PW_TONGUE] ? 239 : 249;
        for (int i = -1; i <= 2; i++) line(x, y + i, ex2, ey2 + i, c);
        fill(ex2 - 2, ey2 - 1, ex2 + 3, ey2 + 4, c);
    }
    for (int i = 0; i < log_count; i++) draw_log(FQ(logs[i].x), FQ(logs[i].y));
    draw_insect(Q(FQ(fly.x)), Q(FQ(fly.y)), 0, fly_golden ? 251 : 0, !((fly_time >> 14) & 1));
    if (fly_golden && (ticks & 8)) pixel(Q(FQ(fly.x)) + 3, Q(FQ(fly.y)) - 4, 1);
    if (dragonfly_on) draw_insect(Q(FQ(dragon_x)), Q(FQ(dragon_y)), 1, 244, !((dragon_time * 6 >> 16) & 1));
    if (bubble.on) draw_bubble(Q(FQ(bubble.x)), Q(FQ(bubble.y)), bubble.type);
    if (heron.state >= 2) draw_heron(TRUNC(heron.x), TRUNC(heron.y), heron.boss, heron.boss && boss_flash && (boss_flash >> 1) & 1);
    if (fish.state == 2) draw_fish(TRUNC(fish.x), TRUNC(fish.y), fish.dir);

    for (int i = 0; i < MAX_RIPPLES; i++) if (ripples[i].life > 0) {
        int x = Q(FQ(ripples[i].x)), y = Q(FQ(ripples[i].y)), w = Q(FQ(ripples[i].width));
        line(x - w, y, x - w / 2, y, 244); line(x + w / 2, y, x + w, y, 244);
        if (ripples[i].life > 10) line(x - w + 2, y + 2, x + w - 2, y + 2, 243);
    }
    if (croc.state) {
        int force = croc.flash > 0 && (croc.flash >> 1) & 1 ? 1 : 0;
        draw_shape(croc_shape, FQ(croc.x) + croc_offset() * 4, FQ(croc.y), -256 * croc.dir, 256, 100, force);
    }
    for (int i = 0; i < MAX_PARTICLES; i++) if (particles[i].life > 0) {
        int x = Q(FQ(particles[i].x)), y = Q(FQ(particles[i].y));
        fill(x, y, x + 2, y + 2, 244);
    }
    if (heron.state == 1) {                          /* aviso da garca: mira pontilhada + "!" */
        int x = W(TRUNC(heron.x)), py = W(pad_y_at(heron.x, slope));
        int fast = heron.timer < 24, c = (heron.timer >> (fast ? 1 : 3)) & 1 ? 251 : 239;
        for (int y = 36 + (ticks & 3); y < py; y += 5) fill(x, y, x + 2, y + 2, c);
        fill(x - 3, 21, x + 6, 34, 0);
        text(x - 1, 24, "!", c);
    }
    if (popup_timer > 0) {
        char s[8] = "+"; number(s + 1, popup_value, 1);
        text(W(popup_x), W(popup_y - (28 - popup_timer) / 3), s, popup_color);
    }
    draw_level();

    char a[28], b[28];
    if (paused) draw_banner("PAUSED", 0, 8, 252);
    else if (tut_step) draw_tutorial(); else if (phase == PH_INTRO && mode == MODE_ENDLESS) {
        draw_banner("ENDLESS", "SURVIVE AS LONG AS YOU CAN", 8, 252);
    } else if (phase == PH_INTRO) {
        a[0] = 0; cat(a, "STAGE "); number(a + 6, stage, 1);
        if (stage <= MAX_STAGE_BEST && save.stage_best[stage - 1]) {
            cat(a, "  BEST "); int n = 0; while (a[n]) n++; number(a + n, save.stage_best[stage - 1], 1);
        }
        b[0] = 0; cat(b, "CATCH "); number(b + 6, goal, 1); cat(b, " FLIES");
        draw_banner(a, b, 8, 252);
    } else if (phase == PH_CLEAR && mode == MODE_ENDLESS) {
        draw_banner(look_name[(look + 1) % LOOK_COUNT], 0, 50, 252);
    } else if (phase == PH_CLEAR) {
        b[0] = 0; cat(b, "BONUS +"); number(b + 7, clear_bonus, 1);
        if (new_stage_best) cat(b, "  NEW BEST!");
        draw_banner("STAGE CLEAR!", b, 50, (ticks / 8) & 1 ? 251 : 252);
    }
    if (!paused && hint && ticks < hint_until && !(phase == PH_INTRO)) draw_banner(hint, 0, 124, 252);
    clip_bottom = SCREEN_H;
    draw_hud();
}

static void draw_menu(void) {
    static const s8 ex[8] = { 0, 45, 65, 45, 0, -45, -65, -45 }, ey[8] = { -16, -14, 0, 14, 16, 14, 0, -14 };
    static const s16 star_x[6] = { 34, 82, 121, 194, 244, 304 }, star_y[6] = { 18, 48, 31, 14, 58, 36 };
    fx t = (ticks % 37700) * 1092;                   /* segundos, periodo ~100 * 2pi */
    int pulse = (t * 3 >> 16) & 1 ? 245 : 252, bob = FQ(fsin(t * 2) * 2);
    dma_copy(draw_page, background, SCREEN_W * SCREEN_H / 4);
    for (int i = 0; i < 4; i++) {
        int o = TRUNC(fsin(t + t / 6 * (i + 1) + I(i)) * 8);
        line_w(75 + i * 42 + o, 138 + i * 10, 96 + i * 42 + o, 138 + i * 10, i & 1 ? 243 : 244);
    }
    for (int i = 0; i < 6; i++) if ((((t * 3 >> 16) + i * 2) & 3) == 0) pixel(W(star_x[i]), W(star_y[i]), 1);

    draw_lotus(100, 15);
    frame(28, 12, 122, 28, pulse, 243); text(40, 17, "LILLY & FLIP", pulse);

    frame(150, 32, 238, 130, 252, 240);
    if (mode == MODE_STAGES) {
        text(181, 38, "TOP 5", pulse);
        for (int i = 0; i < 5; i++) {
            int y = 52 + i * 15; char s[8];
            if (i == latest_position && highlight > 0 && (highlight / 8) % 2 == 0) frame(154, y - 3, 234, y + 9, 245, 243);
            number(s, i + 1, 1); text(158, y, s, 252);
            text(170, y, high_scores[i].initials, 245);
            number(s, high_scores[i].score, 1); text(232 - text_width(s), y, s, 245);
        }
    } else {
        char s[8];
        text(170, 44, "ENDLESS", pulse);
        text(176, 66, "BEST", 252);
        number(s, save.endless_best, 1); text(194 - text_width(s) / 2, 82, s, 245);
        text(160, 106, "NO BOSSES", 2); text(160, 116, "JUST SURVIVE", 2);
    }
    draw_log(4 * 270, 4 * 184);

    frame(2, 56, 36, 92, pulse, 240);
    line(15, 64, 19, 60, pulse); line(19, 60, 23, 64, pulse);
    line(15, 84, 19, 88, pulse); line(19, 88, 23, 84, pulse);
    if (frog_color) text(5, 71, "LILLY", 225); else text(8, 71, "FLIP", 230);
    text(2, 96, frog_color ? "TONGUE+" : "JUMP+", 245);

    /* folha e sapo; bob em 1/4 de unidade */
    draw_pad(125, 118 + (bob >> 2), ex, ey, 0, 5, 0);
    int breath = fsin(t * 3) * 3 >> 16;
    int fy = 105 * 4 + (bob & ~3);
    draw_frog(125 * 4, fy, 192 - breath, 192 + breath, 1, 0);

    frame(40, 114, 148, 134, pulse, 245);
    text(46, 121, "<", 0); text(136, 121, ">", 0);
    { const char *m = mode == MODE_STAGES ? "STAGES" : "ENDLESS"; text(94 - text_width(m) / 2, 121, m, 0); }
    fill(0, 148, SCREEN_W, SCREEN_H, 0);
#ifdef PORT
    if (port_menu_bar(pulse)) return;                /* toque: HAT vai junto na faixa de baixo */
#endif
    if (save.unlocked) text(4, 138, "B:HAT", pulse);
    text(4, 151, "L:SOUND", sfx_paused ? 2 : pulse); text(62, 151, "R:MUSIC", music_paused ? 2 : pulse);
    text(124, 151, "SELECT:CHALLENGES", pulse);
}

static void draw_over(void) {
    char s[24] = "POINTS: ";
    dma_copy(draw_page, background, SCREEN_W * SCREEN_H / 4);
    number(s + 8, score, 3);
    if (state == GAME_OVER) {
        char st[16];
        if (mode == MODE_ENDLESS) { st[0] = 0; cat(st, "LEVEL "); number(st + 6, lvl, 1); }
        else { st[0] = 0; cat(st, "STAGE "); number(st + 6, stage, 1); }
        frame(22, 15, 218, 135, 252, 240);
        text_center((ticks / 13) & 1 ? 34 : 35, "YOU'VE FLIPPED!", 252);
        text_center(54, s, 245);
        text_center(68, st, 245);
        if (new_endless_best) text_center(82, "NEW BEST!", (ticks / 8) & 1 ? 251 : 252);
        frame(66, 98, 174, 120, 252, 245); text_center(106, "PRESS A", 0);
        return;
    }
    frame(12, 4, 228, 156, 252, 240);
    text_center(11, "NEW HIGH SCORE", (ticks / 11) & 1 ? 245 : 252);
    text_center(24, s, 245);
    text(66, 41, "INITIALS:", 252);
    for (int i = 0; i < 3; i++) {
        char c[2] = { initials[i], 0 }; int x = 128 + i * 18;
        if (i == initial_index) frame(x - 5, 36, x + 9, 52, 252, 243);
        text(x, 41, c, i == initial_index ? 252 : 245);
    }
    for (int r = 0; r < 4; r++) for (int k = 0; k < 7; k++) {
        char c[2] = { keyboard[r][k], 0 }; int x = 36 + k * 28, y = 64 + r * 19, on = r == cursor_row && k == cursor_col;
        if (on) frame(x - 5, y - 4, x + 9, y + 10, 252, 230);
        text(x, y, c, on ? 0 : 252);
    }
    text_center(143, "A:CHOOSE  B:ERASE", 245);
}
static void draw_challenges(void) {
    dma_copy(draw_page, background, SCREEN_W * SCREEN_H / 4);
    frame(6, 3, 234, 157, 252, 240);
    text_center(8, "CHALLENGES", 245);
    for (int i = 1; i < HAT_COUNT; i++) {
        int y = 22 + (i - 1) * 20, done = save.unlocked & (1 << i);
        text(12, y, done ? "*" : "-", done ? 251 : 2);
        text(22, y, challenge_text[i], done ? 245 : 252);
        char s[20] = "HAT: "; cat(s, hat_name[i]);
        text(22, y + 9, s, done ? 251 : 2);
    }
    text_center(146, "START:TUTORIAL  SELECT:ABOUT", 252);
}
static void draw_about(void) {
    static const char *const lines[] = {
        "CREATED BY GABRIEL CHRISTINO", "AN INDEPENDENT MAKER DRIVEN BY", "CURIOSITY AND SMALL EXPERIMENTS",
        "FROM ARDUINO AND C TO WEB PAGES,", "ALWAYS LEARNING, BUILDING", "AND DISCOVERING SOMETHING NEW",
        "SPECIAL THANKS TO MY FAMILY", "FOR YOUR SUPPORT, YOUR IDEAS", "AND FOR BEING PART OF MY LIFE" };
    dma_copy(draw_page, background, SCREEN_W * SCREEN_H / 4);
    frame(14, 4, 226, 155, 252, 240);
    text_center(11, "ABOUT & THANKS", 245);
    for (int i = 0; i < 9; i++) text_center(26 + i * 12 + (i > 5) * 4, lines[i], i > 5 ? 245 : 252);
    text_center(142, "PRESS ANY BUTTON", 252);
}

#ifndef PORT
/* --- maquina --- */
static volatile int vblanks;
static IWRAM void irq(void) {
    int flags = REG16(0x202);
    if (flags & 1) { vblanks++; audio_vblank(); }
    REG16(0x202) = flags;
    *(volatile u16 *)0x03007FF8 |= flags;
}
static void wait_vblank(void) { __asm__ volatile("swi 5" ::: "r0", "r1", "r2", "r3", "memory"); }

int main(void) {
    REG16(0x204) = 0x4317;                           /* ROM 3/1 com prefetch, SRAM 8 ciclos */
    REG16(0) = 0x80;
    for (int i = 0; i < 256; i++) PAL[i] = game_palette[i];
    set_look(LOOK_NIGHT);
    REG16(0x50) = 0xE4; REG16(0x54) = 16;            /* escurece BG2 + fundo */
    load_all();
    build_menu_background();
    audio_init();
    *(void (**)(void))0x03007FFC = irq;
    REG16(4) = 8; REG16(0x200) = 1; REG16(0x208) = 1;
    int control = 0x404;
    REG16(0) = control;
    set_buzz(1);
    fade_state = 2; fade_level = 13;
    int last = vblanks;
    for (;;) {
        int n = vblanks - last;
        last += n;
        if (n > 4) n = 4;                            /* se atrasar, a logica recupera */
        while (n--) step();
        draw_page = (u16 *)(control & 0x10 ? 0x06000000 : 0x0600A000);
        if (state == MENU) draw_menu();
        else if (state == PLAYING) draw_game();
        else if (state == ABOUT) draw_about();
        else if (state == CHALLENGES) draw_challenges();
        else draw_over();
        wait_vblank();
        control ^= 0x10;
        REG16(0) = control;
        REG16(0x54) = fade_level * 16 / 13;
        int shaking = state == PLAYING && shake > 0 && !paused;
        REG32(0x28) = shaking ? (rnd(6) - 3) * 256 : 0;
        REG32(0x2C) = shaking ? (rnd(6) - 3) * 256 : 0;
    }
}
#endif
