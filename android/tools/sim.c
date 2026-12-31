/* Testa o nucleo no PC. Uso: sim <roteiro> <pasta> [save]
   Roteiro: linhas "quadros teclas [nome]" (nome = grava PPM no fim do trecho);
   "back" e "pause" chamam os botoes do sistema. "fuzz N semente" aperta teclas ao acaso.
   "icon" grava os icones. */
#include "../app/src/main/cpp/port.c"
#include <stdlib.h>
static unsigned char px[PORT_MAX_W * 160 * 4]; static short pcm[PORT_SAMPLES];
static void ppm(const char *dir, const char *name) {
    char p[600]; snprintf(p, sizeof p, "%s/%s.ppm", dir, name);
    FILE *f = fopen(p, "wb"); if (!f) exit(2);
    fprintf(f, "P6 %d 160 255\n", VIEW_W);
    for (int i = 0; i < VIEW_W * 160; i++) fwrite(px + i * 4, 3, 1, f);
    fclose(f);
}
int main(int argc, char **argv) {
    char line[200], cmd[32], name[64];
    if (argc < 3) return 1;
    port_init(argc > 3 ? argv[3] : 0);
    FILE *f = fopen(argv[1], "r"); if (!f) return 1;
    char w[600]; snprintf(w, sizeof w, "%s/audio.raw", argv[2]); FILE *a = fopen(w, "wb");
    while (fgets(line, sizeof line, f)) {
        int keys = 0, n; name[0] = 0;
        if (sscanf(line, "%31s", cmd) != 1) continue;
        if (!strcmp(cmd, "back")) { printf("back=%d state=%d paused=%d\n", port_back(), state, paused); continue; }
        if (!strcmp(cmd, "pause")) { port_pause(); printf("pause state=%d paused=%d\n", state, paused); continue; }
        if (!strcmp(cmd, "width")) { int v; sscanf(line, "%*s %d", &v); port_width(v); continue; }
        if (!strcmp(cmd, "look")) { int v; sscanf(line, "%*s %d", &v); tutorial_done = 1; tut_step = 0; apply_look(v); rain = v == 1; wind_timer = v == 2 ? 200 : 0; wind_dir = 1; continue; }
        if (!strcmp(cmd, "croc")) { croc.state = 1; croc.dir = 1; croc.x = I(-30 - EDGE); croc.y = I(145); croc.vx = F(2.2); continue; }
        if (!strcmp(cmd, "tongue")) {        /* tongue toque cima dx dy: pega a mosca nessa posicao? */
            int t, up, dx, dy; sscanf(line, "%*s %d %d %d %d", &t, &up, &dx, &dy); port_touch(t);
            for (int i = 0; i < MAX_LOGS; i++) logs[i].y = I(-60);
            bubble.on = dragonfly_on = croc.state = tongue_on = tongue_cooldown = 0; facing = 1;
            fly.x = frog_x + I(22 + dx); fly.y = frog_y + I(dy - 11); int before = score; use_tongue(up);
            printf("toque=%d cima=%d dx=%d dy=%d pegou=%d\n", t, up, dx, dy, score > before); port_touch(1); continue; }
        if (!strcmp(cmd, "step")) { state = PLAYING; tutorial_done = 0; sscanf(line, "%*s %d %d", &tut_step, &touch_mode); tut_timer = tut_flag = tut_caught = 0; hint = 0; continue; }
        if (!strcmp(cmd, "tut")) { tut_step = 4; tut_timer = tut_flag = tut_caught = 0; port_touch(strstr(line, "toque") != 0); continue; }
        if (!strcmp(cmd, "tap")) { int x, y; sscanf(line, "%*s %d %d", &x, &y); int r = port_tap(x, y); printf("tap %d,%d=%d ui=%d frog=%d mode=%d hat=%d sfx=%d music=%d state=%d\n", x, y, r, port_ui(), frog_color, mode, save.hat, !sfx_paused, !music_paused, pending_state); continue; }
        if (!strncmp(cmd, "friends", 7)) {   /* friends = Endless, friendsF = Fases: estado quem_passou|- [nome pontos]... (_ = espaco) */
            static char nm[8][32]; const char *np[8]; int v[8], st, k = 0, at, use; char who[32];
            sscanf(line, "%*s %d %31s%n", &st, who, &at);
            while (k < 8 && sscanf(line + at, "%31s %d%n", nm[k], &v[k], &use) == 2) { for (char *c = nm[k]; *c; c++) if (*c == '_') *c = ' '; np[k] = nm[k]; k++; at += use; }
            if (st != FRIENDS_READY) port_status(st); else port_friends(cmd[7] ? MODE_STAGES : MODE_ENDLESS, k, np, v, who[0] == '-' ? "" : who);
            continue; }
        if (!strcmp(cmd, "bests")) { printf("bests fases=%d endless=%d\n", port_best(0), port_best(1)); continue; }
        if (!strcmp(cmd, "stages")) { mode = MODE_STAGES; tutorial_done = 1; continue; }
        if (!strcmp(cmd, "pt")) { port_language(1); continue; }
        if (!strcmp(cmd, "hint")) { line[strcspn(line, "\r\n")] = 0; static char h[60]; snprintf(h, sizeof h, "%.59s", line + 5); show_hint(h, 60000); phase = PH_NORMAL; continue; }
        if (!strcmp(cmd, "check")) {      /* toda frase tem que caber na tela do jogo */
            system_pt = 1; for (unsigned i = 0; i < sizeof phrases / sizeof *phrases; i++) { const char *t = translate(phrases[i][0]); int w = (text_width)(t), e = (text_width)(phrases[i][0]); if (w > 226 || e > 226) printf("larga: %d %d %s\n", e, w, phrases[i][1]); }
            continue; }
        if (!strcmp(cmd, "best")) { int v; sscanf(line, "%*s %d", &v); save.endless_best = v; continue; }
        if (!strcmp(cmd, "score")) { sscanf(line, "%*s %d", &score); phase = PH_NORMAL; hint = 0; lives = MAX_LIVES; continue; }
        if (!strcmp(cmd, "endless")) { mode = MODE_ENDLESS; tutorial_done = 1; continue; }
        if (!strcmp(cmd, "die")) { alive = 0; continue; }
        if (!strcmp(cmd, "invited")) { port_invited(); continue; }
        if (!strcmp(cmd, "answer") || !strcmp(cmd, "miss")) {     /* resposta certa ou errada */
            int right = 0; for (int i = 0; i < 4; i++) if (gate_answer[i] == gate_a * gate_b) right = i;
            port_tap(45 + (right + (cmd[0] == 'm')) % 4 * 50, 108); continue; }
        if (!strcmp(cmd, "gates")) {        /* sempre uma so certa, sem repetir, e a certa em todos os lugares */
            int at[4] = { 0 }, bad = 0;
            for (int t = 0; t < 40000; t++) { open_gate(0); int hits = 0;
                for (int i = 0; i < 4; i++) { if (gate_answer[i] == gate_a * gate_b) { hits++; at[i]++; } if (gate_answer[i] < 10 || gate_answer[i] > 99) bad++;
                    for (int k = 0; k < i; k++) bad += gate_answer[i] == gate_answer[k]; }
                bad += hits != 1; }
            screen = SC_NONE; printf("gates ruins=%d lugares=%d %d %d %d\n", bad, at[0], at[1], at[2], at[3]); continue; }
        if (!strcmp(cmd, "events")) { int e = port_event(); printf("events=%d screen=%d ui=%d\n", e, screen, port_ui()); continue; }
        if (!strcmp(cmd, "hats")) { save.unlocked = 0x7E; continue; }
        if (!strcmp(cmd, "art")) {          /* cena do convite sem textos, para store/site/invite.png */
            dma_copy(draw_page, background, SCREEN_W * SCREEN_H / 4); draw_pair(98);
            for (int i = 0; i < VIEW_W * 160; i++) { int v = port_pal[view[0][i / VIEW_W * PORT_MAX_W + i % VIEW_W]]; for (int k = 0; k < 3; k++) px[i * 4 + k] = (v >> 5 * k & 31) * 255 / 31; }
            ppm(argv[2], "art"); continue; }
        if (!strcmp(cmd, "highscore")) { state = NEW_HIGH_SCORE; score = 700; new_position = 2; initial_index = 0; over_unlock = 0; continue; }
        if (!strcmp(cmd, "icon")) {
            static const s8 ex[8] = { 0, 28, 40, 28, 0, -28, -40, -28 }, ey[8] = { -12, -9, 0, 9, 12, 9, 0, -9 };
            fill(0, 0, 240, 160, 255); draw_pad(160, 126, ex, ey, 0, 5, 0);
            draw_frog_ex(1, 0, 4 * 158, 4 * 116, 235, 235, 1, 0, 1, 0);
            for (int i = 0; i < 240 * 160; i++) { int c = view[0][i / 240 * PORT_MAX_W + i % 240], v = c == 255 ? 0x7C1F : port_pal[c];
                for (int k = 0; k < 3; k++) px[i * 4 + k] = (v >> 5 * k & 31) << 3; }
            ppm(argv[2], "icon"); continue; }
        if (!strcmp(cmd, "fuzz")) {
            int total, s, seen[6] = { 0 }, best = 0; sscanf(line, "%*s %d %d", &total, &s); srand(s); int k = 0;
            for (int i = 0; i < total; i++) { if (rand() % 7 == 0) k = rand() & rand() & 0x3FF; if (rand() % 3000 == 0) port_width(240 + rand() % 230); if (rand() % 40 == 0) port_tap(rand() % 260 - 10, rand() % 180 - 10);
                if (rand() % 500 == 0) { const char *np[3] = { "FAST FROG 27 TOO LONG", "", "MOON" }; int v[3] = { rand() % 3000 - 100, rand(), rand() % 500 }; if (rand() % 3) port_friends(rand() & 1, rand() % 4, np, v, rand() & 1 ? "MOON" : ""); else port_status(rand() % 6); }
                if (rand() % 5000 == 0) port_invited();
                if (rand() % 900 == 0) port_back();
                port_event(); port_frame(k, px, pcm); seen[state]++; if (stage > best) best = stage; }
            printf("fuzz ok menu=%d play=%d over=%d hs=%d about=%d chall=%d stage=%d\n", seen[0], seen[1], seen[2], seen[3], seen[4], seen[5], best);
            continue; }
        sscanf(line, "%d %i %63s", &n, &keys, name);
        while (n--) { port_frame(keys, px, pcm); fwrite(pcm, 2, PORT_SAMPLES, a); }
        if (name[0]) { ppm(argv[2], name); printf("%s state=%d paused=%d score=%d lives=%d tut=%d\n", name, state, paused, score, lives, tut_step); }
    }
    fclose(a); return 0;
}
