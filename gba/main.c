/* Lilly & Flip - port para Game Boy Advance de legacy/source/main_win32.c.
   O mundo continua em 320x200 (ponto fixo 16.16); so o desenho reduz para 3/4.
   0..188 do mundo vira 0..141 da tela e sobram 19 linhas para o placar. */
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

/* --- estado (mesmos nomes do original, encurtados) --- */
enum { MENU, PLAYING, GAME_OVER, NEW_HIGH_SCORE, ABOUT };
#define MAX_LIVES 5
#define MAX_SCORE 9999
#define MAX_PARTICLES 30
#define MAX_RIPPLES 15
typedef struct { fx x, y, vx, vy; int life; } Particle;
typedef struct { fx x, y, width; int life; } Ripple;
typedef struct { fx x, y, speed; } Falling;
typedef struct { char initials[4]; int score; } HighScore;

static Particle particles[MAX_PARTICLES];
static Ripple ripples[MAX_RIPPLES];
static Falling the_log, fly;
static struct { fx x, y, vx; int state, timer, dir; } croc;
static HighScore high_scores[5];
static const HighScore default_scores[5] = { {"ABC", 120}, {"XYZ", 90}, {"PRO", 60}, {"DEV", 30}, {"DOS", 10} };

static int state = MENU, pending_state, fade_state, fade_level, paused;  /* fade_level 0..13 */
static int ticks;                                    /* quadros de logica; ~60 por segundo */
#define MS(ms) ((ms) * 3 / 50)
static int start_unlock, over_unlock;
static int frog_color, score, lives, alive, difficulty, shake;
static int popup_value, popup_x, popup_y, popup_timer, popup_color;
static int tutorial, tutorial_done, tutorial_start, hint_until, seen_dragonfly, seen_balance;
static const char *hint;
static int next_dragonfly, dragonfly_on, slow_motion;
static fx dragon_x, dragon_y, dragon_vx, dragon_time, fly_time;
static fx frog_x, frog_y, frog_vx, frog_vy;
static int grounded, stun, facing, landing;
static int tongue_on, tongue_timer, tongue_x, tongue_y, tongue_cooldown;
static fx tilt, tilt_speed;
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
    for (int i = 0; i < 4; i++) SRAM[i] = "LNF1"[i];
    for (unsigned i = 0; i < sizeof high_scores; i++) SRAM[4 + i] = p[i];
    SRAM[4 + sizeof high_scores] = checksum(p, sizeof high_scores);
}
static void load_scores(void) {
    u8 *p = (u8 *)high_scores;
    int ok = 1;
    for (int i = 0; i < 4; i++) ok &= SRAM[i] == "LNF1"[i];
    for (unsigned i = 0; i < sizeof high_scores; i++) p[i] = SRAM[4 + i];
    if (!ok || SRAM[4 + sizeof high_scores] != checksum(p, sizeof high_scores))
        for (int i = 0; i < 5; i++) high_scores[i] = default_scores[i];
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

/* --- fluxo --- */
static void go(int s) { if (!fade_state) { pending_state = s; fade_state = 1; } }

static void new_log(fx y) { the_log.x = I(80 + rnd(160)); the_log.y = y; }
static void new_fly(void) { fly.x = I(40 + rnd(240)); fly.y = I(30 + rnd(30)); }

static void reset_round(void) {
    score = 0; lives = MAX_LIVES; alive = 1; difficulty = 0; stun = landing = 0; paused = 0;
    frog_x = I(160); frog_y = I(127); frog_vx = frog_vy = 0; grounded = 1; facing = 1;
    tilt = I(5); tilt_speed = 0;
    next_dragonfly = 40; dragonfly_on = 0; dragon_time = 0; slow_motion = 0;
    tongue_on = tongue_timer = tongue_cooldown = 0; hint = 0; popup_timer = 0; shake = 0;
    for (int i = 0; i < MAX_PARTICLES; i++) particles[i].life = 0;
    for (int i = 0; i < MAX_RIPPLES; i++) ripples[i].life = 0;
    new_log(I(-90)); the_log.speed = F(2.8);
    new_fly(); fly.speed = I(2); fly_time = 0;
    croc.state = 0;
    tutorial = !tutorial_done; tutorial_start = ticks;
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
    grounded = 0; landing = 0; tilt_speed += F(.3) * dir; facing = dir;
}
static void use_tongue(void) {
    if (tongue_on || tongue_cooldown > 0) return;
    int fx_ = TRUNC(frog_x), d_fly = iabs(fx_ - TRUNC(fly.x)), d_log = iabs(fx_ - TRUNC(the_log.x));
    int d_dragon = dragonfly_on ? iabs(fx_ - TRUNC(dragon_x)) : 9999;
    int target = d_dragon <= d_fly && d_dragon <= d_log && dragonfly_on ? 2 : d_fly <= d_log ? 1 : 0;
    int tx = TRUNC(target == 2 ? dragon_x : target ? fly.x : the_log.x);
    int ty = TRUNC(target == 2 ? dragon_y : target ? fly.y : the_log.y);
    int d = tx - fx_;
    if ((facing == 1 && d < -40) || (facing == -1 && d > 40)) { tongue_cooldown = 10; return; }
    tongue_on = 1; tongue_timer = 6; tongue_x = tx; tongue_y = ty;
    if (target == 2) {
        add_score(30); popup(30, tx - 8, ty - 8, 244); splash(dragon_x, dragon_y, 14);
        play_sfx(SFX_COLLECT); slow_motion = 300; dragonfly_on = 0;
    } else if (target == 1) {
        add_score(10); popup(10, tx - 6, ty - 6, 252); splash(fly.x, fly.y, 7);
        play_sfx(SFX_RARE); tilt_speed = mul(tilt_speed, F(.4));
        if (lives < MAX_LIVES) lives++;
        new_fly();
    } else {
        if (the_log.y > 0 && the_log.y < I(140)) { add_score(2); popup(2, tx - 5, ty - 6, 245); new_log(0); }
        tongue_cooldown = 20;
    }
}

static void hurt(int shake_frames, int splashes) {
    slow_motion = 0; dragonfly_on = 0; shake = shake_frames;
    splash(frog_x, frog_y, splashes);
    if (--lives <= 0) alive = 0;
}

static void update_game(void) {
    if (tutorial && ticks - tutorial_start >= MS(6000)) {
        tutorial = 0; tutorial_done = 1; show_hint("CATCH FLIES SCORE HEART", 2600);
    }
    if (ticks < start_unlock) { tilt = mul(tilt, F(.95)); tilt_speed = 0; return; }

    difficulty = score >= 400 ? 4 : score >= 200 ? 3 : score >= 100 ? 2 : score >= 50;
    fx min_log = F(2.8) + F(.45) * difficulty, min_fly = I(2) + F(.25) * difficulty;
    if (the_log.speed < min_log) the_log.speed = min_log;
    if (iabs(fly.speed) < min_fly) fly.speed = fly.speed < 0 ? -min_fly : min_fly;

    /* vitoria-regia: mola + amortecimento */
    fx balance = grounded ? mul(frog_x - I(160), F(.035)) : 0;
    tilt_speed += mul(balance - tilt, F(.032));
    tilt += tilt_speed;
    tilt_speed = mul(tilt_speed, F(.9));
    if (tilt > I(12)) tilt = I(12);
    if (tilt < I(-12)) tilt = I(-12);
    fx slope = mul(tilt, F(.06));
    int pad_y = 142 + TRUNC(mul(frog_x - I(160), slope));

    if (!grounded) {
        frog_vy += F(.62); frog_x += frog_vx; frog_y += frog_vy;
        if (frog_vy > 0 && frog_y >= I(pad_y)) {
            frog_y = I(pad_y); grounded = 1; frog_vx = frog_vy = 0; landing = 5;
            tilt_speed += mul(frog_x - I(160), F(.02));
            splash(frog_x, frog_y, 6); ripple(frog_x, frog_y + I(8));
        }
    } else {
        frog_y = I(pad_y); frog_x += mul(tilt, F(.04));
    }
    if (stun > 0) stun--;
    if (landing > 0) landing--;
    if (tongue_on && --tongue_timer <= 0) tongue_on = 0;
    if (tongue_cooldown > 0) tongue_cooldown--;
    if (frog_x < I(110)) frog_x = I(110);
    if (frog_x > I(210)) frog_x = I(210);

    fly_time += F(.15); fly.x += fly.speed; fly.y += mul(fsin(fly_time), F(.6));
    if ((fly.x < I(10) && fly.speed < 0) || (fly.x > I(310) && fly.speed > 0)) fly.speed = -fly.speed;

    if (!dragonfly_on && score >= next_dragonfly) {
        dragonfly_on = 1;
        next_dragonfly += 50 + rnd(30) - difficulty * 4;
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

    if (!tutorial) {
        the_log.y += slow_motion > 0 ? mul(the_log.speed, F(.35)) : the_log.speed;
        int log_pad_y = 142 + TRUNC(mul(the_log.x - I(160), slope));
        if (the_log.y >= frog_y - I(15) && the_log.y <= frog_y &&
            frog_x >= the_log.x - I(51) && frog_x <= the_log.x + I(14)) {
            stun = 90 + difficulty * 8;
            hurt(12, 10); new_log(0); play_sfx(SFX_HIT);
        }
        if (the_log.y >= I(log_pad_y - 4) && the_log.y <= I(log_pad_y + 4) &&
            the_log.x >= I(95) && the_log.x <= I(225)) {
            tilt_speed += mul(the_log.x - I(160), F(.05));
            new_log(0); the_log.speed += F(.25); play_sfx(SFX_HIT);
        }
        if (the_log.y > I(185)) {
            splash(the_log.x, I(180), 8); ripple(the_log.x, I(180)); new_log(0); play_sfx(SFX_HIT);
        }
        if (!seen_balance && iabs(tilt) >= I(8)) { seen_balance = 1; show_hint("KEEP LILLYPAD BALANCED", 2200); }
    }

    if (grounded && iabs(tilt) >= F(11.5)) {        /* virou a folha */
        hurt(18, 16);
        if (lives > 0) {
            tilt = tilt_speed = 0; frog_x = I(150); frog_y = I(127); frog_vx = frog_vy = 0;
            stun = 50; the_log.y = I(-50);
        }
    }

    if (croc.state == 0) {
        int chance = 400 - difficulty * 60;
        if (!tutorial && score >= 100 && rnd(chance < 130 ? 130 : chance) == 0) {
            croc.state = 1; croc.dir = rnd(2) ? 1 : -1;
            croc.x = croc.dir == 1 ? I(-30) : I(350); croc.y = I(145);
            croc.vx = (F(2.2) + F(.2) * difficulty) * croc.dir;
        }
    } else if (croc.state == 1) {
        croc.x += croc.vx;
        if (croc.dir == 1 ? croc.x >= I(100) : croc.x <= I(220)) { croc.state = 2; croc.timer = 40; }
        if (rnd(8) == 0) ripple(croc.x, croc.y + I(4));
    } else if (croc.state == 2) {
        if (--croc.timer == 20) {
            tilt_speed += croc.dir == 1 ? F(3.5) : F(-3.5); shake = 14;
            ripple(I(160), I(142)); splash(I(160), I(142), 14); play_sfx(SFX_HIT);
        }
        if (croc.timer <= 0) { croc.state = 3; croc.vx = -croc.vx; }
    } else {
        croc.x += croc.vx;
        if (croc.x < I(-40) || croc.x > I(360)) croc.state = 0;
    }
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
        if (alive != 1) return;
        if (k & KEY_START) { paused = !paused; set_buzz(!paused); return; }
        if (paused || ticks < start_unlock) return;
        if (grounded && (k & (KEY_LEFT | KEY_RIGHT | KEY_A | KEY_B))) play_sfx(SFX_CROAK);
        if (grounded && (k & KEY_LEFT)) jump(-1);
        else if (grounded && (k & KEY_RIGHT)) jump(1);
        if (k & (KEY_A | KEY_B)) use_tongue();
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
    previous = now;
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
        if (state == PLAYING) reset_round(); else if (state == MENU) set_buzz(1);
    } else if (fade_state == 2 && --fade_level <= 0) fade_state = 0;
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

static IWRAM void draw_shape(const s16 *p, int cx, int cy, int scale_x, int scale_y, int base) {
    int x[10], y[10], n;
    while ((n = *p++)) {
        int c = *p++;
        for (int i = 0; i < n; i++) { x[i] = Q(cx + ((*p++ * scale_x) >> 7)); y[i] = Q(cy + ((*p++ * scale_y) >> 7)); }
        polygon(x, y, n, c >= 100 && c <= 103 ? c - 100 + base : c);
    }
}
/* As cores do sapo ficam em sequencia na paleta: 230..233 (Flip) e 225..228 (Lilly). */
static void draw_frog(int cx, int cy, int sx, int sy, int dir, int jumping) {
    draw_shape(jumping ? frog_jump : frog_idle, cx, cy, sx * dir, sy, frog_color ? 225 : 230);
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
static void build_backgrounds(void) {
    static const u8 band_end[8] = { 30, 50, 60, 70, 75, 110, 130, 214 };
    static const u8 band_color[8] = { 240, 241, 242, 243, 239, 244, 243, 242 };
    static const s16 star_x[15] = { 25, 60, 95, 130, 165, 200, 235, 270, 305, 45, 115, 185, 255, 290, 80 };
    static const s16 star_y[15] = { 10, 25, 15, 35, 8, 20, 30, 12, 22, 50, 45, 55, 62, 40, 68 };
    static const int mx[12] = { 0, 12, 20, 24, 20, 12, 0, -12, -20, -24, -20, -12 };
    static const int my[12] = { -24, -20, -12, 0, 12, 20, 24, 20, 12, 0, -12, -20 };
    u16 *page = draw_page;
    draw_page = background; clip_bottom = SCREEN_H;
    for (int i = 0, y = 0; i < 8; y = band_end[i++]) fill(0, W(y), SCREEN_W, W(band_end[i]), band_color[i]);
    for (int i = 0; i < background_line_count; i++) {
        const ScreenLine *l = &background_lines[i];
        line_w(l->x0, l->y0, l->x1, l->y1, l->color);
    }
    for (int i = 0; i < 15; i++) pixel(W(star_x[i]), W(star_y[i]), 1);
    for (int i = 0; i < 12; i++) {
        int j = (i + 1) % 12;
        int x[3] = { 275, 275 + mx[i], 275 + mx[j] }, y[3] = { 28, 28 + my[i], 28 + my[j] };
        poly_w(x, y, 3, i < 4 ? 131 : i < 6 ? 132 : 133);
    }
    for (int i = 0; i < background_plant_count; i++) {
        const RenderShape *p = &background_plants[i];
        poly_w(p->vertex_x, p->vertex_y, p->vertex_count, p->color);
    }
    draw_small_pad(55, 145);
    dma_copy(background_game, background, sizeof background / 4);
    draw_page = background_game; clip_bottom = WORLD_BOTTOM;
    draw_small_pad(250, 100); draw_small_pad(270, 120);
    clip_bottom = SCREEN_H; draw_page = page;
}

static void number(char *s, int v, int digits) {
    while ((digits < 4 && v >= 1000) || (digits < 3 && v >= 100) || (digits < 2 && v >= 10)) digits++;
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

static void draw_hud(void) {
    static const u8 heart[6] = { 0x36, 0x7F, 0x7F, 0x3E, 0x1C, 0x08 };
    char s[8];
    fill(0, WORLD_BOTTOM, SCREEN_W, SCREEN_H, 0);
    text(4, 147, "LIFE", 252);
    for (int i = 0; i < MAX_LIVES; i++)
        for (int r = 0; r < 6; r++)
            for (int b = 0; b < 7; b++) if (heart[r] >> b & 1) pixel(32 + i * 9 + b, 147 + r, i < lives ? 252 : 2);
    s[0] = 'L'; s[1] = 'V'; s[2] = '1' + difficulty; s[3] = 0;
    text(84, 147, s, 252);
    if (slow_motion > 0 && (slow_motion / 10) % 2 == 0) text(109, 147, "* SLOW MO *", 244);
    text(181, 147, "SC", 252); number(s, score, 3); text(197, 147, s, 252);
    if (!tongue_cooldown) { line(228, 146, 231, 149, 252); line(231, 149, 229, 149, 252); line(229, 149, 233, 153, 252); }
}

static void draw_insect(int x, int y, int body, int c, int flap) {   /* 1:1, para continuar visivel */
    if (body) line(x - 5, y, x + 5, y, c);
    else { fill(x - 1, y - 1, x + 2, y + 2, 0); }
    for (int s = -1; s <= 1; s += 2) {
        if (flap) { line(x + s, y - 1, x + 4 * s, y - 4, 1); line(x + 2 * s, y - 1, x + 4 * s, y - 3, 1); }
        else { line(x + 2 * s, y - 1, x + 5 * s, y - 2, 1); line(x + 2 * s, y, x + 5 * s, y - 1, 1); }
        if (body) line(x + s, y + 1, x + 4 * s, y + (flap ? 4 : 2), 1);
    }
}

static void draw_game(void) {
    static const s8 ex[8] = { 0, 65, 90, 65, 0, -65, -90, -65 }, ey[8] = { -22, -20, 0, 20, 22, 20, 0, -20 };
    clip_bottom = WORLD_BOTTOM;
    dma_copy(draw_page, background_game, WORLD_BOTTOM * SCREEN_W / 4);
    fx slope = mul(tilt, F(.06));
    int ry = 147 + TRUNC(tilt_speed * 3);
    line_w(65, ry + 12, 255, ry + 12, 244); line_w(75, ry + 14, 245, ry + 14, 244);
    draw_pad(160, 142, ex, ey, slope, 6);

    int sx = FQ(frog_x) + 40, sy = FQ(frog_y + mul(frog_x - I(160), slope) / 2) - 16;
    int kx = 230, ky = 230;                          /* 0.90 em 8.8 */
    if (!grounded) { kx = 215; ky = 251; }
    else if (landing) { kx += landing * 26 / 5; ky -= landing * 36 / 5; }
    draw_frog(sx, sy, kx, ky, facing, !grounded);

    if (stun > 0) for (int i = 0; i < 2; i++) {
        fx a = stun * F(.35) + i * PI;
        int x = Q(sx + FQ(fsin(a + PI / 2) * 14)), y = Q(sy - 136 + FQ(fsin(a * 2) * 4));
        fill(x - 1, y, x + 2, y + 1, 251); fill(x, y - 1, x + 1, y + 2, 251);
    }
    if (tongue_on) {
        int x = Q(sx + 50 * facing), y = Q(sy - 29);
        for (int i = -1; i <= 2; i++) line(x, y + i, W(tongue_x), W(tongue_y) + i, 249);
    }
    draw_log(FQ(the_log.x), FQ(the_log.y));
    draw_insect(Q(FQ(fly.x)), Q(FQ(fly.y)), 0, 0, !((fly_time >> 14) & 1));
    if (dragonfly_on) draw_insect(Q(FQ(dragon_x)), Q(FQ(dragon_y)), 1, 244, !((dragon_time * 6 >> 16) & 1));

    for (int i = 0; i < MAX_RIPPLES; i++) if (ripples[i].life > 0) {
        int x = Q(FQ(ripples[i].x)), y = Q(FQ(ripples[i].y)), w = Q(FQ(ripples[i].width));
        line(x - w, y, x - w / 2, y, 244); line(x + w / 2, y, x + w, y, 244);
        if (ripples[i].life > 10) line(x - w + 2, y + 2, x + w - 2, y + 2, 243);
    }
    if (croc.state) {
        int off = croc.state == 2 ? (20 - iabs(20 - croc.timer)) * croc.dir : 0;
        draw_shape(croc_shape, FQ(croc.x) + off * 4, FQ(croc.y), -256 * croc.dir, 256, 100);
    }
    for (int i = 0; i < MAX_PARTICLES; i++) if (particles[i].life > 0) {
        int x = Q(FQ(particles[i].x)), y = Q(FQ(particles[i].y));
        fill(x, y, x + 2, y + 2, 244);
    }
    if (popup_timer > 0) {
        char s[6] = "+"; number(s + 1, popup_value, 1);
        text(W(popup_x), W(popup_y - (28 - popup_timer) / 3), s, popup_color);
    }
    const char *t = 0;
    if (paused) t = "PAUSED";
    else if (tutorial) {
        int e = ticks - tutorial_start;
        t = e < MS(1500) ? "GET READY" : e < MS(3800) ? "LEFT RIGHT JUMP BALANCE" : "A USE TONGUE";
    } else if (hint && ticks < hint_until) t = hint;
    if (t) {
        int w = text_width(t), x = (SCREEN_W - w) / 2;
        frame(x - 7, 4, x + w + 6, 18, 252, 240); text(x, 8, t, 252);
    }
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

    frame(154, 32, 236, 130, 252, 240); text(181, 38, "TOP 5", pulse);
    for (int i = 0; i < 5; i++) {
        int y = 52 + i * 15; char s[8];
        if (i == latest_position && highlight > 0 && (highlight / 8) % 2 == 0) frame(158, y - 3, 232, y + 9, 245, 243);
        number(s, i + 1, 1); text(163, y, s, 252);
        text(177, y, high_scores[i].initials, 245);
        number(s, high_scores[i].score, 3); text(203, y, s, 245);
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
        frame(22, 15, 218, 135, 252, 240);
        text_center((ticks / 13) & 1 ? 44 : 45, "YOU'VE FLIPPED!", 252);
        text_center(66, s, 245);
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
    for (int i = 0; i < 256; i++) ((volatile u16 *)0x05000000)[i] = game_palette[i];
    REG16(0x50) = 0xE4; REG16(0x54) = 16;            /* escurece BG2 + fundo */
    load_scores();
    build_backgrounds();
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
