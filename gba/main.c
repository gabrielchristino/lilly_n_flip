/* Lilly & Flip - port para Game Boy Advance de legacy/source/main_win32.c.
   O mundo continua em 320x200 (ponto fixo 16.16); so o desenho reduz para 3/4.
   0..188 do mundo vira 0..141 da tela e sobram 19 linhas para o placar.

   Versao 2: fases com objetivo e chefe, ceu que muda (dia -> noite), combos,
   power-ups, garca, peixe, vento, chuva, varios troncos e controle mais fino
   (pulo variavel, controle no ar, lingua com alcance e mira para cima). */
#include "gba.h"

typedef s32 fx;
#define F(v) ((fx)((v) * 65536.0 + ((v) < 0 ? -0.5 : 0.5)))
#define I(v) ((fx)((v) * 65536))
#define TRUNC(v) ((v) / 65536)
#define WORLD_BOTTOM 141
static inline fx mul(fx a, fx b) { return (fx)(((s64)a * b) >> 16); }
static int iabs(int v) { return v < 0 ? -v : v; }
static fx fsin(fx rad) { return sin_table[(u32)(((s64)rad * 2670177) >> 32) & 255] * 4; }
#define PI F(3.14159265)

/* --- estado --- */
enum { MENU, PLAYING, GAME_OVER, NEW_HIGH_SCORE, ABOUT };
enum { PH_INTRO, PH_NORMAL, PH_BOSS, PH_CLEAR };
enum { PW_SHIELD, PW_TONGUE, PW_MAGNET, PW_COUNT };
#define MAX_LIVES 5
#define MAX_SCORE 99999
#define MAX_PARTICLES 30
#define MAX_RIPPLES 15
#define MAX_LOGS 3
typedef struct { fx x, y, vx, vy; int life; } Particle;
typedef struct { fx x, y, width; int life; } Ripple;
typedef struct { fx x, y, speed; } Falling;
typedef struct { char initials[4]; int score; } HighScore;

static Particle particles[MAX_PARTICLES];
static Ripple ripples[MAX_RIPPLES];
static Falling logs[MAX_LOGS], fly;
static int log_count, fly_golden;
static struct { fx x, y, vx; int state, timer, dir, boss, hp, flash, wait; } croc;
static struct { fx x, y; int state, timer; } heron;
static struct { fx x, y, vx, vy; int state, timer, dir, hit_pad; } fish;
static struct { fx x, y, t; int type, on; } bubble;
static HighScore high_scores[5];
static const HighScore default_scores[5] = { {"ABC", 1200}, {"XYZ", 900}, {"PRO", 600}, {"DEV", 300}, {"DOS", 100} };

static int state = MENU, pending_state, fade_state, fade_level, paused;  /* fade_level 0..13 */
static int ticks;                                    /* quadros de logica; ~60 por segundo */
#define MS(ms) ((ms) * 3 / 50)
static int start_unlock, over_unlock;
static int frog_color, score, lives, alive, difficulty, shake;
static int popup_value, popup_x, popup_y, popup_timer, popup_color;
static int tutorial, tutorial_done, tutorial_start, hint_until, seen_dragonfly, seen_balance, seen_power;
static const char *hint;
static int next_dragonfly, dragonfly_on, slow_motion;
static fx dragon_x, dragon_y, dragon_vx, dragon_time, fly_time;
static fx frog_x, frog_y, frog_vx, frog_vy;
static int grounded, stun, facing, landing, invuln, jump_dir, jump_buffer, buffer_dir;
static int tongue_on, tongue_timer, tongue_x, tongue_y, tongue_cooldown;
static fx tilt, tilt_speed;
static int keys_now;
/* fases */
static int stage, phase, phase_timer, goal, caught, look, rain, clear_bonus;
static int combo, combo_timer, combo_flash, pw_timer[PW_COUNT];
static int next_heron, next_fish, next_wind, next_bubble, wind_dir, wind_timer, wind_warn;
static char initials[4] = "A  ";
static int initial_index, cursor_col, cursor_row, new_position = -1, latest_position = -1, highlight;
static const char keyboard[4][8] = { "ABCDEFG", "HIJKLMN", "OPQRSTU", "VWXYZ&<" };

static u32 seed = 0x1234567;
static int rnd(int n) { seed = seed * 1664525 + 1013904223; return (int)(((seed >> 16) * (u32)n) >> 16); }

/* --- save (SRAM, 8 bits) --- */
#define SRAM ((volatile u8 *)0x0E000000)
static u8 checksum(const u8 *p, int n) { u8 c = 0x5A; while (n--) c = c * 31 + *p++; return c; }
static void save_scores(void) {
    const u8 *p = (const u8 *)high_scores;
    for (int i = 0; i < 4; i++) SRAM[i] = "LNF2"[i];
    for (unsigned i = 0; i < sizeof high_scores; i++) SRAM[4 + i] = p[i];
    SRAM[4 + sizeof high_scores] = checksum(p, sizeof high_scores);
}
static void load_scores(void) {
    u8 *p = (u8 *)high_scores;
    int ok = 1, old = 1;
    for (int i = 0; i < 4; i++) { ok &= SRAM[i] == "LNF2"[i]; old &= SRAM[i] == "LNF1"[i]; }
    for (unsigned i = 0; i < sizeof high_scores; i++) p[i] = SRAM[4 + i];
    if ((!ok && !old) || SRAM[4 + sizeof high_scores] != checksum(p, sizeof high_scores))
        for (int i = 0; i < 5; i++) high_scores[i] = default_scores[i];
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
#define PAL ((volatile u16 *)0x05000000)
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
static void add_combo(int n) {
    int before = multiplier();
    combo += n; combo_timer = MS(4500);
    if (multiplier() > before) combo_flash = 45;
}

/* --- fluxo --- */
static void go(int s) { if (!fade_state) { pending_state = s; fade_state = 1; } }

static void new_log(int i, fx y) { logs[i].x = I(80 + rnd(160)); logs[i].y = y; }
static void new_fly(void) {
    fly.x = I(40 + rnd(240)); fly.y = I(30 + rnd(30));
    fly_golden = stage >= 2 && rnd(6) == 0;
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
/* As cores do sapo ficam em sequencia na paleta: 230..233 (Flip) e 225..228 (Lilly). */
static void draw_frog(int cx, int cy, int sx, int sy, int dir, int jumping) {
    draw_shape(jumping ? frog_jump : frog_idle, cx, cy, sx * dir, sy, frog_color ? 225 : 230, 0);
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
static void draw_pad(int cx, int cy, const s8 *ex, const s8 *ey, fx slope, int thick) {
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
        polygon(px, py, 4, 223);
    }
}
static void draw_small_pad(int cx, int cy) {
    static const s8 ex[8] = { 0, 12, 16, 12, 0, -12, -16, -12 }, ey[8] = { -4, -3, 0, 3, 4, 3, 0, -3 };
    draw_pad(cx, cy, ex, ey, 0, 2);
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
static void dma_copy(void *dst, const void *src, int words) {
    REG32(0xD4) = (u32)src; REG32(0xD8) = (u32)dst; REG32(0xDC) = 0x84000000 | words;
}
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

/* --- fases --- */
static void begin_stage(int s) {
    /* 1..5: dia, tarde, por do sol, anoitecer, noite; depois por do sol/anoitecer/noite com chuva */
    stage = s; look = s <= 5 ? s - 1 : LOOK_SUNSET + (s - 6) % 3; rain = s >= 6;
    difficulty = s - 1 > 6 ? 6 : s - 1;
    goal = 4 + 2 * s > 16 ? 16 : 4 + 2 * s; caught = 0;
    phase = PH_INTRO; phase_timer = tutorial ? MS(6000) : MS(2600);
    log_count = s >= 6 ? 3 : s >= 3 ? 2 : 1;
    for (int i = 0; i < MAX_LOGS; i++) { new_log(i, I(-90 - i * 120)); logs[i].speed = F(2.8); }
    new_fly(); fly.speed = I(2); fly_time = 0;
    croc.state = 0; croc.boss = 0; heron.state = 0; fish.state = 0; bubble.on = 0;
    wind_timer = wind_warn = 0; dragonfly_on = 0;
    next_dragonfly = MS(12000) + rnd(MS(4000));
    next_heron = MS(5000) + rnd(MS(4000));
    next_fish = MS(6000) + rnd(MS(4000));
    next_wind = MS(7000) + rnd(MS(4000));
    next_bubble = MS(9000) + rnd(MS(6000));
    set_look(look);
    build_game_background(look);
}
static void start_boss(void) {
    phase = PH_BOSS;
    croc.state = 0; croc.boss = 1; croc.wait = 70; croc.dir = 1; croc.flash = 0;
    croc.hp = 2 + (stage > 6 ? 6 : stage) / 2;
    heron.state = heron.state == 1 ? 0 : heron.state; wind_warn = 0;
    show_hint("BOSS: HIT THE CROC WITH TONGUE", 2800);
}
static void stage_clear(void) {
    phase = PH_CLEAR; phase_timer = 150;
    clear_bonus = 50 * stage + 20 * lives;
    add_score(clear_bonus);
    croc.state = 0; croc.boss = 0; wind_timer = wind_warn = 0;
    play_sfx(SFX_RARE);
}

static void reset_round(void) {
    score = 0; lives = MAX_LIVES; alive = 1; stun = landing = invuln = jump_buffer = 0; paused = 0;
    frog_x = I(160); frog_y = I(127); frog_vx = frog_vy = 0; grounded = 1; facing = 1;
    tilt = I(5); tilt_speed = 0; slow_motion = 0;
    tongue_on = tongue_timer = tongue_cooldown = 0; hint = 0; popup_timer = 0; shake = 0;
    combo = combo_timer = combo_flash = 0;
    for (int i = 0; i < PW_COUNT; i++) pw_timer[i] = 0;
    for (int i = 0; i < MAX_PARTICLES; i++) particles[i].life = 0;
    for (int i = 0; i < MAX_RIPPLES; i++) ripples[i].life = 0;
    tutorial = !tutorial_done; tutorial_start = ticks;
#ifndef START_STAGE
#define START_STAGE 1
#endif
    begin_stage(START_STAGE);
    start_unlock = ticks + MS(1500);
    set_buzz(1);
}
static void round_over(void) {
    alive = -1; over_unlock = ticks + MS(3000);
    new_position = -1;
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
    save_scores();
}

static void jump(int dir) {
    frog_vx = (stun ? I(1) : F(1.95)) * dir; frog_vy = stun ? F(-3.7) : F(-6.8);
    grounded = 0; landing = 0; tilt_speed += F(.3) * dir; facing = dir; jump_dir = dir;
    play_sfx(SFX_CROAK);
}

/* Cabeca do jacare (mundo), contando o bote. */
static int croc_offset(void) {
    if (croc.state != 2) return 0;
    if (croc.timer > 40) return (croc.timer >> 2) & 1 ? croc.dir : -croc.dir;     /* tremendo */
    return (20 - iabs(20 - croc.timer)) * croc.dir;
}
static int croc_head_x(void) { return TRUNC(croc.x) + croc_offset() + 25 * croc.dir; }

/* Lingua: alcance limitado; com CIMA segurado mira so em cima. */
enum { T_NONE, T_BUBBLE, T_DRAGON, T_FLY, T_LOG, T_CROC };
static void use_tongue(int up) {
    if (tongue_on || tongue_cooldown > 0) return;
    int mx = TRUNC(frog_x) + 10 + 12 * facing, my = TRUNC(frog_y) - 11;
    int reach = pw_timer[PW_TONGUE] ? 240 : 120;
    int best = T_NONE, best_d = 0x7FFFFFFF, bx = 0, by = 0, best_log = 0;
    for (int kind = T_BUBBLE; kind <= T_CROC; kind++) {
        for (int i = 0; i < (kind == T_LOG ? log_count : 1); i++) {
            int x, y, w = 1;
            if (kind == T_BUBBLE) { if (!bubble.on) continue; x = TRUNC(bubble.x); y = TRUNC(bubble.y); }
            else if (kind == T_DRAGON) { if (!dragonfly_on) continue; x = TRUNC(dragon_x); y = TRUNC(dragon_y); }
            else if (kind == T_FLY) { x = TRUNC(fly.x); y = TRUNC(fly.y); }
            else if (kind == T_LOG) {
                if (logs[i].y <= 0 || logs[i].y >= I(140)) continue;
                x = TRUNC(logs[i].x) - 18; y = TRUNC(logs[i].y); w = 3;
            } else {
                if (croc.state != 2) continue;
                x = croc_head_x(); y = TRUNC(croc.y) - 4;
            }
            int dx = x - mx, dy = y - my;
            if (up ? iabs(dx) > 55 : dx * facing < -40) continue;
            int d = dx * dx + dy * dy;
            if (d > reach * reach) continue;
            d *= w;
            if (d < best_d) { best_d = d; best = kind; bx = x; by = y; best_log = i; }
        }
    }
    tongue_on = 1; tongue_timer = 8;
    if (best == T_NONE) {                            /* errou: estica e volta */
        tongue_x = up ? mx : mx + facing * reach * 3 / 5;
        tongue_y = up ? my - reach * 3 / 5 : my - reach * 2 / 5;
        tongue_cooldown = 30;
        return;
    }
    tongue_x = bx; tongue_y = by;
    int m = multiplier();
    if (best == T_BUBBLE) {
        static const char *const names[PW_COUNT] = { "SHIELD!", "LONG TONGUE!", "FLY MAGNET!" };
        pw_timer[bubble.type] = bubble.type == PW_SHIELD ? MS(20000) : MS(15000);
        bubble.on = 0; splash(bubble.x, bubble.y, 10); play_sfx(SFX_COLLECT);
        show_hint(names[bubble.type], 1400);
    } else if (best == T_DRAGON) {
        add_combo(1); m = multiplier();
        add_score(30 * m); popup(30 * m, bx - 8, by - 8, 244); splash(dragon_x, dragon_y, 14);
        play_sfx(SFX_COLLECT); slow_motion = 300; dragonfly_on = 0;
    } else if (best == T_FLY) {
        int v = fly_golden ? 50 : 10;
        add_combo(fly_golden ? 2 : 1); m = multiplier();
        add_score(v * m); popup(v * m, bx - 6, by - 6, fly_golden ? 251 : 252); splash(fly.x, fly.y, fly_golden ? 14 : 7);
        play_sfx(fly_golden ? SFX_COLLECT : SFX_RARE); tilt_speed = mul(tilt_speed, F(.4));
        if (lives < MAX_LIVES) lives++;
        if (phase == PH_NORMAL) caught += fly_golden ? 2 : 1;
        new_fly();
    } else if (best == T_LOG) {
        add_score(2); popup(2, bx - 5, by - 6, 245); new_log(best_log, 0);
        tongue_cooldown = 20;
    } else {
        croc.flash = 24; play_sfx(SFX_HIT); shake = 8;
        splash(I(bx), I(by), 10);
        if (croc.boss) {
            add_score(40 * m); popup(40 * m, bx - 8, by - 12, 239);
            if (--croc.hp <= 0) { croc.state = 4; croc.vx = 0; add_score(100); }
            else { croc.state = 3; croc.vx = -croc.dir * F(3.5); }
        } else {
            add_score(20); popup(20, bx - 8, by - 12, 239);
            croc.state = 3; croc.vx = -croc.dir * F(3.5);
        }
        tongue_cooldown = 12;
    }
}

/* Dano: escudo absorve (exceto virar a folha). Devolve 1 se perdeu vida. */
static int hurt(int shake_frames, int splashes, int force) {
    if (!force && invuln > 0) return 0;
    if (!force && pw_timer[PW_SHIELD]) {
        pw_timer[PW_SHIELD] = 0; invuln = 40; shake = 6;
        splash(frog_x, frog_y - I(10), 12); play_sfx(SFX_RARE);
        return 0;
    }
    combo = 0; combo_timer = 0; slow_motion = 0; dragonfly_on = 0; shake = shake_frames; invuln = 60;
    splash(frog_x, frog_y, splashes);
    if (--lives <= 0) alive = 0;
    return 1;
}

static int pad_y_at(fx x, fx slope) { return 142 + TRUNC(mul(x - I(160), slope)); }

static void update_hazards(fx slope) {
    int normal = phase == PH_NORMAL;
    int fcx = TRUNC(frog_x) + 10, fcy = TRUNC(frog_y) - 10;

    /* garca: marca o alvo, segue o sapo um pouco e mergulha */
    if (heron.state == 0) {
        if (normal && stage >= 2 && --next_heron <= 0) {
            heron.state = 1; heron.timer = 84 - 4 * difficulty; heron.x = I(fcx); heron.y = I(-70);
        }
    } else if (heron.state == 1) {
        if (heron.timer > 30) heron.x += (I(fcx) - heron.x) / 14;
        if (--heron.timer <= 0) heron.state = 2;
    } else if (heron.state == 2) {
        heron.y += F(9);
        int hx = TRUNC(heron.x);
        if (iabs(hx - fcx) < 16 && heron.y >= frog_y - I(24) && heron.y <= frog_y + I(6)) {
            if (hurt(10, 8, 0)) { stun = 40; play_sfx(SFX_HIT); }
        }
        int py = pad_y_at(heron.x, slope);
        if (hx > 72 && hx < 248 && heron.y >= I(py)) {
            tilt_speed += mul(heron.x - I(160), F(.04));
            splash(heron.x, I(py), 10); ripple(heron.x, I(py + 6)); play_sfx(SFX_HIT); heron.state = 3;
        } else if (heron.y >= I(160)) {
            splash(heron.x, I(160), 10); ripple(heron.x, I(165)); heron.state = 3;
        }
    } else {
        heron.y -= F(5);
        if (heron.y < I(-90)) { heron.state = 0; next_heron = MS(9000) - difficulty * MS(500) + rnd(MS(5000)); }
    }

    /* peixe: bolhas de aviso, salta em arco por cima da folha */
    if (fish.state == 0) {
        if (normal && stage >= 4 && --next_fish <= 0) {
            fish.state = 1; fish.timer = 54; fish.dir = rnd(2) ? 1 : -1; fish.hit_pad = 0;
            fish.x = fish.dir == 1 ? I(40 + rnd(15)) : I(265 + rnd(15)); fish.y = I(152);
        }
    } else if (fish.state == 1) {
        if (fish.timer % 12 == 0) ripple(fish.x, I(156));
        if (--fish.timer <= 0) {
            fish.state = 2; fish.vx = (F(2.0) + rnd(14) * F(.1) + difficulty * F(.08)) * fish.dir; fish.vy = F(-7.2);
            splash(fish.x, I(152), 8);
        }
    } else {
        fish.x += fish.vx; fish.y += fish.vy; fish.vy += F(.3);
        int x = TRUNC(fish.x), y = TRUNC(fish.y);
        if (iabs(x - fcx) < 14 && iabs(y - fcy) < 14) { if (hurt(8, 8, 0)) { stun = 20; play_sfx(SFX_HIT); } }
        if (!fish.hit_pad && fish.vy > 0 && x > 80 && x < 240 && y >= pad_y_at(fish.x, slope) - 2) {
            fish.hit_pad = 1; tilt_speed += mul(fish.x - I(160), F(.05)) + fish.dir * F(.4);
            splash(fish.x, fish.y, 8); play_sfx(SFX_HIT);
        }
        if (fish.y > I(185)) {
            splash(fish.x, I(180), 8); ripple(fish.x, I(180)); fish.state = 0;
            next_fish = MS(8000) - difficulty * MS(300) + rnd(MS(5000));
        }
    }

    /* vento: aviso, depois empurra a folha, o sapo no ar, moscas e troncos */
    if (!wind_timer && !wind_warn && normal && stage >= 3 && --next_wind <= 0) {
        wind_dir = rnd(2) ? 1 : -1; wind_warn = 75;
        show_hint(wind_dir > 0 ? "WIND >>>" : "<<< WIND", 1200);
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
}

static void update_croc(void) {
    if (croc.state == 0) {
        if (croc.boss) {
            if (--croc.wait > 0) return;
        } else {
            int chance = 400 - difficulty * 45;
            if (!(phase == PH_NORMAL && stage >= 3 && rnd(chance < 130 ? 130 : chance) == 0)) return;
            croc.dir = rnd(2) ? 1 : -1;
        }
        croc.state = 1;
        croc.x = croc.dir == 1 ? I(-30) : I(350); croc.y = I(145);
        croc.vx = (F(2.2) + F(.2) * difficulty) * croc.dir;
    } else if (croc.state == 1) {
        croc.x += croc.vx;
        if (croc.dir == 1 ? croc.x >= I(100) : croc.x <= I(220)) {
            croc.state = 2;
            croc.timer = croc.boss ? 40 + (44 - 3 * difficulty) : 40;    /* chefe espera antes do bote */
        }
        if (rnd(8) == 0) ripple(croc.x, croc.y + I(4));
    } else if (croc.state == 2) {
        if (--croc.timer == 20) {
            fx push = croc.boss ? F(3.5) + F(.15) * difficulty : F(3.5);
            tilt_speed += croc.dir == 1 ? push : -push; shake = 14;
            ripple(I(160), I(142)); splash(I(160), I(142), 14); play_sfx(SFX_HIT);
            if (croc.boss && grounded && iabs(TRUNC(frog_x) + 10 - croc_head_x()) < 24) {   /* mordida */
                if (hurt(14, 10, 0)) stun = 30;
            }
        }
        if (croc.timer <= 0) { croc.state = 3; croc.vx = -croc.vx; }
    } else if (croc.state == 3) {
        croc.x += croc.vx;
        if (croc.x < I(-40) || croc.x > I(360)) {
            croc.state = 0;
            if (croc.boss) { croc.wait = 50; croc.dir = -croc.dir; }
        }
    } else {                                         /* chefe derrotado: afunda */
        croc.y += F(.8);
        if (ticks % 6 == 0) ripple(croc.x, I(150));
        if (croc.y > I(190)) stage_clear();
    }
    if (croc.flash > 0) croc.flash--;
}

static void update_game(void) {
    if (ticks < start_unlock) { tilt = mul(tilt, F(.95)); tilt_speed = 0; return; }

    if (phase == PH_INTRO && --phase_timer <= 0) {
        phase = PH_NORMAL;
        if (tutorial) { tutorial = 0; tutorial_done = 1; show_hint("CATCH FLIES SCORE HEART", 2600); }
    }
    if (phase == PH_CLEAR) {
        if (--phase_timer <= 13 && fade_state == 0) fade_level = 13 - (phase_timer < 0 ? 0 : phase_timer);
        if (phase_timer <= 0 && fade_state == 0) {
            begin_stage(stage + 1);
            frog_x = I(160); frog_vx = frog_vy = 0; grounded = 1; tilt = I(3); tilt_speed = 0; stun = 0;
            fade_state = 2; fade_level = 13;
            return;
        }
    }
    int active = phase == PH_NORMAL || phase == PH_BOSS;

    fx min_log = F(2.8) + F(.3) * difficulty, min_fly = I(2) + F(.25) * difficulty;
    for (int i = 0; i < log_count; i++) if (logs[i].speed < min_log) logs[i].speed = min_log;
    if (iabs(fly.speed) < min_fly) fly.speed = fly.speed < 0 ? -min_fly : min_fly;

    /* vitoria-regia: mola + amortecimento */
    fx balance = grounded ? mul(frog_x - I(160), F(.035)) : 0;
    tilt_speed += mul(balance - tilt, F(.032));
    tilt += tilt_speed;
    tilt_speed = mul(tilt_speed, F(.9));
    if (tilt > I(12)) tilt = I(12);
    if (tilt < I(-12)) tilt = I(-12);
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
        dragon_x = from_left ? I(-20) : I(340); dragon_vx = from_left ? F(3.8) : F(-3.8);
        dragon_y = I(15 + rnd(30));
        if (!seen_dragonfly) { seen_dragonfly = 1; show_hint("DRAGONFLY THIRTY SLOW MO", 2800); }
    }
    if (dragonfly_on) {
        dragon_time += F(.25); dragon_x += dragon_vx; dragon_y += mul(fsin(dragon_time), F(2.5));
        if (dragon_x < I(-40) || dragon_x > I(360)) dragonfly_on = 0;
    }
    if (slow_motion > 0) slow_motion--;

    /* bolha de power-up: cai devagar balancando */
    if (!bubble.on && active && --next_bubble <= 0) {
        bubble.on = 1; bubble.type = rnd(PW_COUNT); bubble.x = I(70 + rnd(180)); bubble.y = I(-10); bubble.t = 0;
        next_bubble = MS(14000) + rnd(MS(10000));
        if (!seen_power) { seen_power = 1; show_hint("GRAB THE BUBBLE WITH TONGUE", 2400); }
    }
    if (bubble.on) {
        bubble.t += F(.07); bubble.y += F(.45); bubble.x += mul(fsin(bubble.t), F(.7));
        if (bubble.y > I(135)) { bubble.on = 0; splash(bubble.x, bubble.y, 6); }
    }

    if (active) {
        fx fall = slow_motion > 0 ? F(.35) : I(1);
        for (int i = 0; i < log_count; i++) {
            Falling *lg = &logs[i];
            lg->y += mul(lg->speed, fall);
            int log_pad_y = pad_y_at(lg->x, slope);
            if (lg->y >= frog_y - I(15) && lg->y <= frog_y &&
                frog_x >= lg->x - I(51) && frog_x <= lg->x + I(14)) {
                if (hurt(12, 10, 0)) stun = 90 + difficulty * 8;
                new_log(i, -I(rnd(60))); play_sfx(SFX_HIT);
            }
            if (lg->y >= I(log_pad_y - 4) && lg->y <= I(log_pad_y + 4) && lg->x >= I(95) && lg->x <= I(225)) {
                tilt_speed += mul(lg->x - I(160), F(.05));
                new_log(i, -I(rnd(60))); lg->speed += F(.25); play_sfx(SFX_HIT);
            }
            if (lg->y > I(185)) {
                splash(lg->x, I(180), 8); ripple(lg->x, I(180)); new_log(i, -I(rnd(60))); play_sfx(SFX_HIT);
            }
        }
        if (!seen_balance && iabs(tilt) >= I(8)) { seen_balance = 1; show_hint("KEEP LILLYPAD BALANCED", 2200); }
    }

    if (phase != PH_CLEAR && grounded && iabs(tilt) >= F(11.5)) {        /* virou a folha */
        hurt(18, 16, 1);
        if (lives > 0) {
            tilt = tilt_speed = 0; frog_x = I(150); frog_y = I(127); frog_vx = frog_vy = 0;
            stun = 50; for (int i = 0; i < log_count; i++) logs[i].y = I(-50 - i * 60);
        }
    }

    if (phase != PH_CLEAR) { update_croc(); update_hazards(slope); }

    for (int i = 0; i < PW_COUNT; i++) if (pw_timer[i] > 0) pw_timer[i]--;
    if (combo_timer > 0 && --combo_timer == 0) combo = 0;
    if (combo_flash > 0) combo_flash--;
    if (phase == PH_NORMAL && caught >= goal) start_boss();
    if (lives <= 0) set_buzz(0);
}

/* --- entrada --- */
static void press(int k) {
    if (fade_state == 1) return;
    if (state == ABOUT) { go(MENU); return; }
    if (k & KEY_R) music_paused = !music_paused;
    if (k & KEY_L) sfx_paused = !sfx_paused;
    int ok = k & (KEY_A | KEY_B | KEY_START);
    if (state == MENU) {
        if (k & (KEY_UP | KEY_DOWN)) frog_color ^= 1;
        else if (k & KEY_SELECT) go(ABOUT);
        else if (ok) { seed ^= ticks * 2654435761u; go(PLAYING); }
    } else if (state == PLAYING) {
        if (alive != 1 || fade_state) return;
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
static void read_keys(void) {           /* reproduz a repeticao de tecla do Windows */
    static int previous, held;
    int now = ~REG16(0x130) & 0x3FF, k = now & ~previous;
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
        else { set_look(LOOK_NIGHT); if (state == MENU) set_buzz(1); }
    } else if (fade_state == 2 && --fade_level <= 0) fade_state = 0;
}

static void number(char *s, int v, int digits) {
    while ((digits < 5 && v >= 10000) || (digits < 4 && v >= 1000) || (digits < 3 && v >= 100) || (digits < 2 && v >= 10)) digits++;
    s[digits] = 0;
    while (digits--) { s[digits] = '0' + v % 10; v /= 10; }
}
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
    char s[12];
    fill(0, WORLD_BOTTOM, SCREEN_W, SCREEN_H, 0);
    for (int i = 0; i < MAX_LIVES; i++)
        for (int r = 0; r < 6; r++)
            for (int b = 0; b < 7; b++) if (heart[r] >> b & 1) pixel(4 + i * 9 + b, 148 + r, i < lives ? 252 : 2);
    if (phase == PH_BOSS) {
        text(52, 147, "BOSS", 239);
        for (int i = 0; i < croc.hp; i++) fill(78 + i * 6, 148, 82 + i * 6, 153, 239);
    } else {
        int n = 0;
        s[n++] = 'S'; number(s + n, stage, 1); while (s[n]) n++;
        s[n++] = ' '; number(s + n, caught > goal ? goal : caught, 1); while (s[n]) n++;
        s[n++] = '/'; number(s + n, goal, 1);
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

static void draw_insect(int x, int y, int body, int c, int flap) {   /* 1:1, para continuar visivel */
    if (body) line(x - 5, y, x + 5, y, c);
    else { fill(x - 1, y - 1, x + 2, y + 2, c); }
    for (int s = -1; s <= 1; s += 2) {
        if (flap) { line(x + s, y - 1, x + 4 * s, y - 4, 1); line(x + 2 * s, y - 1, x + 4 * s, y - 3, 1); }
        else { line(x + 2 * s, y - 1, x + 5 * s, y - 2, 1); line(x + 2 * s, y, x + 5 * s, y - 1, 1); }
        if (body) line(x + s, y + 1, x + 4 * s, y + (flap ? 4 : 2), 1);
    }
}

static void draw_heron(int x, int y) {               /* mundo; (x,y) = ponta do bico */
    int bx[3] = { x - 3, x + 3, x }, by[3] = { y - 14, y - 14, y };
    int hx[4] = { x - 6, x + 6, x + 5, x - 5 }, hy[4] = { y - 23, y - 23, y - 13, y - 13 };
    int wx[4] = { x - 16, x + 16, x + 11, x - 11 }, wy[4] = { y - 74, y - 74, y - 52, y - 52 };
    int tx[3] = { x - 16, x - 22, x - 10 }, ty[3] = { y - 74, y - 66, y - 66 };
    poly_w(wx, wy, 4, 1);
    poly_w(tx, ty, 3, 2);
    for (int i = -1; i <= 1; i++) line(W(x) + i, W(y - 52), W(x) + i, W(y - 22), 1);
    poly_w(hx, hy, 4, 1);
    poly_w(bx, by, 3, 251);
    pixel(W(x) + 2, W(y - 19), 0);
}
static void draw_fish(int x, int y, int dir) {
    int bx[4] = { x - 8, x, x + 8, x }, by[4] = { y, y - 4, y, y + 4 };
    int tx[3] = { x - 7 * dir, x - 13 * dir, x - 13 * dir }, ty[3] = { y, y - 5, y + 5 };
    poly_w(tx, ty, 3, 236);
    poly_w(bx, by, 4, 235);
    pixel(W(x + 4 * dir), W(y - 1), 0);
}
static void draw_bubble(int x, int y, int type) {   /* tela */
    static const s8 ox[8] = { -3, 3, 7, 7, 3, -3, -7, -7 }, oy[8] = { -7, -7, -3, 3, 7, 7, 3, -3 };
    int px[8], py[8];
    for (int i = 0; i < 8; i++) { px[i] = x + ox[i]; py[i] = y + oy[i]; }
    polygon(px, py, 8, pw_color[type]);
    line(x - 4, y - 5, x - 1, y - 6, 1);
    text(x - 2, y - 3, pw_letter[type], 0);
}

static void draw_banner(const char *a, const char *b, int y, int border) {
    int wa = text_width(a), wb = b ? text_width(b) : 0, w = wa > wb ? wa : wb, x = (SCREEN_W - w) / 2;
    frame(x - 7, y, x + w + 6, y + (b ? 26 : 14), border, 240);
    text((SCREEN_W - wa) / 2, y + 4, a, border);
    if (b) text((SCREEN_W - wb) / 2, y + 15, b, 245);
}

static void draw_game(void) {
    static const s8 ex[8] = { 0, 65, 90, 65, 0, -65, -90, -65 }, ey[8] = { -22, -20, 0, 20, 22, 20, 0, -20 };
    clip_bottom = WORLD_BOTTOM;
    dma_copy(draw_page, background_game, WORLD_BOTTOM * SCREEN_W / 4);
    fx slope = mul(tilt, F(.06));
    if (rain) for (int i = 0; i < 28; i++) {
        int x = (i * 73 + ticks) % 330 - 5, y = (i * 41 + ticks * 5) % 190;
        line_w(x, y, x - 1, y + 5, 133);
    }
    if (wind_timer) for (int i = 0; i < 7; i++) {
        int x = ((i * 97 + ticks * 7 * wind_dir) % 380 + 380) % 380 - 30, y = 18 + i * 15;
        line_w(x, y, x + 20, y, 132);
    }
    int ry = 147 + TRUNC(tilt_speed * 3);
    line_w(65, ry + 12, 255, ry + 12, 244); line_w(75, ry + 14, 245, ry + 14, 244);
    draw_pad(160, 142, ex, ey, slope, 6);

    int sx = FQ(frog_x) + 40, sy = FQ(frog_y + mul(frog_x - I(160), slope) / 2) - 16;
    int kx = 230, ky = 230;                          /* 0.90 em 8.8 */
    if (!grounded) { kx = 215; ky = 251; }
    else if (landing) { kx += landing * 26 / 5; ky -= landing * 36 / 5; }
    if (!(invuln > 0 && (invuln >> 2) & 1)) draw_frog(sx, sy, kx, ky, facing, !grounded);
    if (pw_timer[PW_SHIELD] && !(pw_timer[PW_SHIELD] < MS(2500) && (ticks / 6) & 1)) {
        static const s8 ox[8] = { -6, 6, 14, 14, 6, -6, -14, -14 }, oy[8] = { -16, -16, -8, 6, 14, 14, 6, -8 };
        int cx = Q(sx), cy = Q(sy) - 6;
        for (int i = 0; i < 8; i++) { int j = (i + 1) & 7; line(cx + ox[i], cy + oy[i], cx + ox[j], cy + oy[j], 133); }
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
    if (heron.state >= 2) draw_heron(TRUNC(heron.x), TRUNC(heron.y));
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

    char a[24], b[24];
    if (paused) draw_banner("PAUSED", 0, 4, 252);
    else if (phase == PH_INTRO && tutorial) {
        int e = ticks - tutorial_start;
        draw_banner(e < MS(1500) ? "GET READY" : e < MS(3800) ? "LEFT RIGHT JUMP BALANCE" : "A TONGUE  UP+A AIM UP", 0, 4, 252);
    } else if (phase == PH_INTRO) {
        int n = 6; for (int i = 0; i < 6; i++) a[i] = "STAGE "[i];
        number(a + n, stage, 1);
        n = 6; for (int i = 0; i < 6; i++) b[i] = "CATCH "[i];
        number(b + n, goal, 1); while (b[n]) n++;
        for (int i = 0; i < 7; i++) b[n + i] = " FLIES"[i];
        draw_banner(a, b, 4, 252);
    } else if (phase == PH_CLEAR) {
        int n = 7; for (int i = 0; i < 7; i++) b[i] = "BONUS +"[i];
        number(b + n, clear_bonus, 1);
        draw_banner("STAGE CLEAR!", b, 50, (ticks / 8) & 1 ? 251 : 252);
    } else if (hint && ticks < hint_until) draw_banner(hint, 0, 4, 252);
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

    frame(150, 32, 238, 130, 252, 240); text(181, 38, "TOP 5", pulse);
    for (int i = 0; i < 5; i++) {
        int y = 52 + i * 15; char s[8];
        if (i == latest_position && highlight > 0 && (highlight / 8) % 2 == 0) frame(154, y - 3, 234, y + 9, 245, 243);
        number(s, i + 1, 1); text(158, y, s, 252);
        text(170, y, high_scores[i].initials, 245);
        number(s, high_scores[i].score, 1); text(232 - text_width(s), y, s, 245);
    }
    draw_log(4 * 270, 4 * 184);

    frame(2, 56, 36, 92, pulse, 240);
    line(15, 64, 19, 60, pulse); line(19, 60, 23, 64, pulse);
    line(15, 84, 19, 88, pulse); line(19, 88, 23, 84, pulse);
    if (frog_color) text(5, 71, "LILLY", 225); else text(8, 71, "FLIP", 230);

    /* folha e sapo; bob em 1/4 de unidade */
    draw_pad(125, 118 + (bob >> 2), ex, ey, 0, 5);
    int breath = fsin(t * 3) * 3 >> 16;
    int fy = 105 * 4 + (bob & ~3);
    draw_frog(125 * 4, fy, 192 - breath, 192 + breath, 1, 0);
    int blink = ticks % 228;
    if (blink > 180 && blink < 188) fill(Q(500 + 4), Q(fy - 94), Q(500 + 76), Q(fy - 86), frog_color ? 225 : 230);

    frame(40, 114, 148, 134, pulse, 245); text(80, 121, "START", 0);
    fill(0, 148, SCREEN_W, SCREEN_H, 0);
    text(4, 151, "L:SOUND", sfx_paused ? 2 : pulse); text(80, 151, "R:MUSIC", music_paused ? 2 : pulse);
    text(159, 151, "SELECT:ABOUT", pulse);
}

static void draw_over(void) {
    char s[16] = "POINTS: ";
    dma_copy(draw_page, background, SCREEN_W * SCREEN_H / 4);
    number(s + 8, score, 3);
    if (state == GAME_OVER) {
        char st[12] = "STAGE "; number(st + 6, stage, 1);
        frame(22, 15, 218, 135, 252, 240);
        text_center((ticks / 13) & 1 ? 40 : 41, "YOU'VE FLIPPED!", 252);
        text_center(60, s, 245);
        text_center(74, st, 245);
        frame(66, 94, 174, 116, 252, 245); text_center(102, "PRESS A", 0);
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
static void draw_about(void) {
    static const char *const lines[] = {
        "CREATED BY GABRIEL CHRISTINO", "AN INDEPENDENT MAKER DRIVEN BY", "CURIOSITY AND SMALL EXPERIMENTS",
        "FROM ARDUINO AND C TO WEB PAGES", "ALWAYS LEARNING BUILDING AND", "DISCOVERING SOMETHING NEW",
        "SPECIAL THANKS TO MY FAMILY", "FOR YOUR SUPPORT YOUR IDEAS AND", "FOR BEING PART OF MY LIFE" };
    dma_copy(draw_page, background, SCREEN_W * SCREEN_H / 4);
    frame(14, 4, 226, 155, 252, 240);
    text_center(11, "ABOUT & THANKS", 245);
    for (int i = 0; i < 9; i++) text_center(26 + i * 12 + (i > 5) * 4, lines[i], i > 5 ? 245 : 252);
    text_center(142, "PRESS ANY BUTTON", 252);
}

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
    load_scores();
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
