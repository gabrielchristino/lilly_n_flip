/* Ranking de amigos (so no Android). Incluido por port.c. Aqui ficam as telas; quem fala com o
   Google Play Games e Social.java, que recebe os pedidos por port_event() e devolve a lista. */
#define MAX_FRIENDS 25
#define NAME_LEN 14
/* Uma lista por modo (MODE_STAGES, MODE_ENDLESS), do maior para o menor, sem o jogador. */
typedef struct { char name[NAME_LEN + 1]; int score; } Friend;
static Friend friends[2][MAX_FRIENDS];
static int friend_count[2], friend_status = FRIENDS_OFF, list_mode;
static char news[2][NAME_LEN + 1];                   /* quem passou o jogador desde a ultima visita */
static int events;
enum { SC_NONE, SC_LIST, SC_GATE };
static int screen, gate_for, gate_a, gate_b, gate_digit, gate_errors, invited;
static int best_before, last_score, passed_timer, passed_any;   /* disputa durante a partida */
static char passed_name[NAME_LEN + 1];

static void copy_name(char *d, const char *s) {
    int n = 0;
    for (; s && *s && n < NAME_LEN; s++) if ((*s >= 'A' && *s <= 'Z') || (*s && strchr(" 0123456789&+:'!*|</>-.", *s))) d[n++] = *s;
    d[n] = 0;
}
void port_status(int status) {
    friend_status = status;
    friend_count[0] = friend_count[1] = 0;
    news[0][0] = news[1][0] = 0;
}
void port_friends(int m, int n, const char *const *names, const int *scores, const char *who) {
    Friend *f = friends[m];
    friend_status = FRIENDS_READY;
    friend_count[m] = 0;
    for (int i = 0; i < n && friend_count[m] < MAX_FRIENDS; i++) {
        if (scores[i] <= 0) continue;
        int v = scores[i] > 99999 ? 99999 : scores[i], k = friend_count[m]++;
        for (; k && f[k - 1].score < v; k--) f[k] = f[k - 1];
        copy_name(f[k].name, names[i]); f[k].score = v;
        if (!f[k].name[0]) copy_name(f[k].name, "FRIEND");
    }
    if (who[0]) { copy_name(news[m], who); return; }
    int keep = 0;                                    /* aviso ainda nao visto fica, se o amigo continua na frente */
    for (int i = 0; i < friend_count[m]; i++) keep |= f[i].score > port_best(m) && !strcmp(f[i].name, news[m]);
    if (!keep) news[m][0] = 0;
}
/* Modo com novidade: primeiro o que esta no menu; -1 = nenhum. */
static int news_mode(void) { return news[mode][0] ? mode : news[!mode][0] ? !mode : -1; }

/* Recorde do jogador em Fases. O TOP 5 nao serve, porque vem com recordes de exemplo: este fica no fim do
   arquivo do save, fora de SaveData, e na primeira vez sai do TOP 5 sem os exemplos. */
enum { STAGES_AT = 512 };
static int stages_best;
static void save_stages_best(void) {
    u8 *p = port_sram + STAGES_AT;
    memcpy(p, "STB1", 4); memcpy(p + 4, &stages_best, 4); p[8] = checksum(p, 8);
}
static void load_stages_best(void) {
    const u8 *p = port_sram + STAGES_AT;
    stages_best = 0;
    if (!memcmp(p, "STB1", 4) && p[8] == checksum(p, 8)) { memcpy(&stages_best, p + 4, 4); return; }
    for (int i = 0; i < 5; i++) {
        int sample = 0;
        for (int k = 0; k < 5; k++) sample |= high_scores[i].score == default_scores[k].score && !memcmp(high_scores[i].initials, default_scores[k].initials, 3);
        if (!sample && high_scores[i].score > stages_best) stages_best = high_scores[i].score;
    }
}
int port_event(void) { int e = events; events = 0; return e; }
int port_best(int m) { return m == MODE_ENDLESS ? save.endless_best : stages_best; }
void port_invited(void) { invited = 1; }

static void open_gate(int act) {                     /* convites e login so com um adulto */
    screen = SC_GATE; gate_for = act; gate_digit = 0;
    gate_a = 6 + rnd(4); gate_b = 6 + rnd(4);        /* resposta sempre com dois digitos */
}
static void open_list(void) {
    int m = news_mode();
    list_mode = m < 0 ? mode : m;
    screen = SC_LIST; news[list_mode][0] = 0;
    if (friend_status != FRIENDS_OFF && friend_status != FRIENDS_BUSY) events |= EV_REFRESH;
}
static const char *next_friend(int m, int points, int *gap) {      /* o amigo mais perto, acima de points */
    for (int i = friend_count[m] - 1; i >= 0; i--) if (friends[m][i].score > points) { *gap = friends[m][i].score - points; return friends[m][i].name; }
    return 0;
}

/* --- botoes: a mesma lista desenha e recebe o toque --- */
enum { AC_BACK = 1, AC_ON, AC_OFF, AC_SIGN_IN, AC_CONSENT, AC_INVITE, AC_RANKING, AC_RETRY, AC_STAGES, AC_ENDLESS, AC_DIGIT };
typedef struct { int x0, y0, x1, y1; const char *s; int act; } Button;
static int friend_buttons(Button *b) {
    static const char digit[10][2] = { "1", "2", "3", "4", "5", "6", "7", "8", "9", "0" };
    int n = 0;
    if (screen == SC_GATE) {
        for (int i = 0; i < 10; i++) {
            int x = 22 + i % 5 * 40, y = 88 + i / 5 * 21;
            b[n++] = (Button){ x, y, x + 36, y + 18, digit[i], AC_DIGIT + digit[i][0] - '0' };
        }
        b[n++] = (Button){ 72, 133, 168, 151, "BACK", AC_BACK };
        return n;
    }
    if (friend_status == FRIENDS_READY) {
        b[n++] = (Button){ 18, 8, 72, 23, "STAGES", AC_STAGES };
        b[n++] = (Button){ 76, 8, 130, 23, "ENDLESS", AC_ENDLESS };
        b[n++] = (Button){ 18, 132, 84, 151, "INVITE", AC_INVITE };
        b[n++] = (Button){ 88, 132, 154, 151, "RANKING", AC_RANKING };
        b[n++] = (Button){ 158, 132, 222, 151, "BACK", AC_BACK };
    } else {
        static const char *const s[] = { "TURN ON", 0, "SIGN IN", "SHOW FRIENDS", 0, "TRY AGAIN" };
        static const int act[] = { AC_ON, 0, AC_SIGN_IN, AC_CONSENT, 0, AC_RETRY };
        if (s[friend_status]) b[n++] = (Button){ 22, 132, 118, 151, s[friend_status], act[friend_status] };
        b[n] = (Button){ n ? 122 : 72, 132, n ? 218 : 168, 151, "BACK", AC_BACK }; n++;
    }
    if (friend_status != FRIENDS_OFF) b[n++] = (Button){ 166, 8, 222, 23, "TURN OFF", AC_OFF };
    return n;
}
static void gate_key(int d) {
    if (!gate_digit) { if (d) gate_digit = d; return; }
    if (gate_digit * 10 + d == gate_a * gate_b) {
        gate_errors = 0; screen = SC_LIST;
        events |= gate_for == AC_ON ? EV_ON : gate_for == AC_INVITE ? EV_INVITE : EV_ADD;
    } else if (++gate_errors >= 3) { gate_errors = 0; screen = SC_NONE; }
    else open_gate(gate_for);
}
static int friends_tap(int x, int y) {
    Button b[12];
    int n = friend_buttons(b);
    for (int i = 0; i < n; i++) if (x >= b[i].x0 - 2 && x < b[i].x1 + 3 && y >= b[i].y0 - 2 && y < b[i].y1 + 3) {
        switch (b[i].act) {
        case AC_BACK: gate_errors = 0; screen = SC_NONE; break;
        case AC_ON: case AC_INVITE: gate_errors = 0; open_gate(b[i].act); break;
        case AC_OFF: events |= EV_OFF; break;
        case AC_SIGN_IN: events |= EV_SIGN_IN; break;
        case AC_CONSENT: events |= EV_CONSENT; break;
        case AC_RANKING: events |= list_mode == MODE_ENDLESS ? EV_RANKING : EV_RANKING_STAGES; break;
        case AC_STAGES: list_mode = MODE_STAGES; news[list_mode][0] = 0; break;
        case AC_ENDLESS: list_mode = MODE_ENDLESS; news[list_mode][0] = 0; break;
        case AC_RETRY: events |= EV_REFRESH; break;
        default: gate_key(b[i].act - AC_DIGIT);
        }
        return 1;
    }
    return 0;
}

/* --- um passo por quadro, depois de step() --- */
static void friends_step(void) {
    static int was;
    if (state != MENU || fade_state == 1) screen = SC_NONE;
    else if (invited && !fade_state && screen != SC_GATE) { invited = gate_errors = 0; open_gate(0); }
    if (state == PLAYING) {
        const Friend *f = friends[mode];
        if (was != PLAYING || score < last_score) { best_before = port_best(mode); passed_timer = passed_any = last_score = 0; }
        if (score > last_score) {
            for (int i = 0; i < friend_count[mode]; i++)
                if (f[i].score < score && f[i].score >= last_score && f[i].score >= best_before) {
                    copy_name(passed_name, f[i].name); passed_timer = 150; passed_any = 1; break;
                }
            last_score = score;
        }
        if (passed_timer && !paused) passed_timer--;
        if (mode == MODE_STAGES && alive == -1 && score > stages_best) {     /* round_over ja rodou */
            stages_best = score; save_stages_best();
            events |= EV_BEST; news[MODE_STAGES][0] = 0;
        }
    }
    if (state == GAME_OVER && was != GAME_OVER && new_endless_best && mode == MODE_ENDLESS) { events |= EV_BEST; news[MODE_ENDLESS][0] = 0; }
    was = state;
}

/* --- desenho --- */
static void mid(int x, int y, const char *s, int c) { text(x - text_width(s) / 2, y, s, c); }
static int gap_text(char *s, int m, int points, const char *after) {        /* "50" + after + nome */
    int gap;
    const char *who = next_friend(m, points, &gap);
    if (!who) return 0;
    number(s, gap, 1); cat(s, after); cat(s, who);
    return 1;
}
static void draw_ranking(void) {
    const Friend *f = friends[list_mode];
    int count = friend_count[list_mode], total = count + 1, me = 0, best = port_best(list_mode);
    while (me < count && f[me].score >= best) me++;
    int first = me - 3;                              /* 5 linhas, com o jogador sempre a vista */
    if (first > total - 5) first = total - 5;
    if (first < 0) first = 0;
    for (int i = 0; i < 5 && first + i < total; i++) {
        int k = first + i, mine = k == me, y = 34 + i * 16, v = mine ? best : f[k < me ? k : k - 1].score;
        char s[12];
        if (mine) frame(20, y - 4, 220, y + 10, 245, 243);
        number(s, k + 1, 1); text(26, y, s, 252);
        if (mine) text(44, y, "YOU", 252); else (text)(44, y, f[k < me ? k : k - 1].name, 245);    /* nome nao se traduz */
        number(s, v, 1); text(214 - text_width(s), y, s, mine ? 252 : 245);
    }
    char s[48];
    if (!count) mid(120, 118, "INVITE A FRIEND TO COMPETE!", 251);
    else if (gap_text(s, list_mode, best, " POINTS TO PASS ")) mid(120, 118, s, 251);
    else mid(120, 118, "YOU ARE IN THE LEAD!", 251);
}
static void draw_friends(void) {
    static const char *const help[][3] = {
        { "SEE YOUR FRIENDS' BEST SCORES", "AND TRY TO BEAT THEM!", "USES GOOGLE PLAY GAMES" },
        { "LOADING...", "", "" },
        { "SIGN IN TO GOOGLE PLAY GAMES", "TO SEE YOUR FRIENDS", "" },
        { "PLAY GAMES NEEDS YOUR OK", "TO SHOW YOUR FRIENDS HERE", "" },
        { "", "", "" },
        { "COULD NOT OPEN PLAY GAMES", "CHECK THE CONNECTION", "" } };
    Button b[12];
    dma_copy(draw_page, background, SCREEN_W * SCREEN_H / 4);
    frame(12, 4, 228, 156, 252, 240);
    if (screen == SC_GATE) {
        char s[24];
        const char *title = gate_for == AC_ON ? "TURN ON THE FRIENDS RANKING" : gate_for == AC_INVITE ? "INVITE A FRIEND" : "FRIEND INVITE";
        const char *l1 = gate_for == AC_ON ? "FRIENDS WILL SEE YOUR PLAY" : gate_for == AC_INVITE ? "ANYONE WITH YOUR LINK SEES" : "SOMEONE SENT YOU A LINK";
        const char *l2 = gate_for == AC_ON ? "GAMES NAME AND BEST SCORES" : gate_for == AC_INVITE ? "YOUR PLAY GAMES NAME" : "TO BECOME FRIENDS";
        mid(120, 10, title, 252);
        mid(120, 21, l1, 245); mid(120, 30, l2, 245);
        mid(120, 40, "ONLY ADD PEOPLE YOU KNOW", 245);
        /* a conta diz para quem e, o que fazer e quantos numeros faltam */
        if (gate_errors) mid(120, 54, "WRONG! TRY THIS ONE", (ticks / 16) & 1 ? 239 : 251);
        else mid(120, 54, "ADULT: TYPE THE ANSWER", 251);
        number(s, gate_a, 1); cat(s, " X "); number(s + 4, gate_b, 1);
        text(106 - text_width(s), 71, s, 252);
        fill(112, 72, 118, 73, 252); fill(112, 75, 118, 76, 252);       /* a fonte nao tem o sinal de igual */
        for (int i = 0; i < 2; i++) {
            int on = i == (gate_digit != 0), x = 128 + i * 20;
            frame(x, 66, x + 17, 82, on && (ticks / 16) & 1 ? 251 : 252, 243);
        }
        if (gate_digit) { number(s, gate_digit, 1); mid(137, 71, s, 252); }
    } else {
        if (friend_status == FRIENDS_READY) draw_ranking();
        else text(22, 12, "FRIENDS", 252);
        if (friend_status != FRIENDS_READY) for (int i = 0; i < 3; i++) mid(120, 56 + i * 14, help[friend_status][i], i == 2 ? 2 : 245);
    }
    int n = friend_buttons(b);
    for (int i = 0; i < n; i++) {
        int off = b[i].act == AC_OFF || b[i].act == (list_mode == MODE_ENDLESS ? AC_STAGES : AC_ENDLESS);     /* apagado: aba fechada */
        frame(b[i].x0, b[i].y0, b[i].x1, b[i].y1, off ? 2 : 252, off ? 240 : 245);
        int fresh = (b[i].act == AC_STAGES && news[MODE_STAGES][0]) || (b[i].act == AC_ENDLESS && news[MODE_ENDLESS][0]);
        mid((b[i].x0 + b[i].x1) / 2 + 1, (b[i].y0 + b[i].y1) / 2 - 3, b[i].s, fresh ? 251 : off ? 2 : 0);
    }
}
static void draw_race(void) {                        /* por cima da partida, do menu e do fim */
    char s[48];
    int m = news_mode();
    if (state == MENU && m >= 0 && touch_mode) {
        s[0] = 0; cat(s, news[m]); cat(s, " PASSED YOU!");
        int w = text_width(s) / 2 + 6;
        frame(120 - w, 135, 120 + w, 147, 251, 240); mid(120, 138, s, (ticks / 16) & 1 ? 251 : 252);
    }
    if (!friend_count[mode]) return;
    if (state == PLAYING && !paused && alive == 1 && !tut_step && phase == PH_NORMAL) {
        int gap, from = score > best_before ? score : best_before - 1;
        const char *who = next_friend(mode, from, &gap);
        s[0] = 0;
        if (passed_timer) { cat(s, "YOU PASSED "); cat(s, passed_name); cat(s, "!"); }
        else if (who && (gap += from - score) <= 100) { cat(s, who); cat(s, ": "); int n = cat(s, ""); number(s + n, gap, 1); cat(s, " TO GO"); }
        if (s[0]) { int w = text_width(s) / 2 + 6; frame(120 - w, 19, 120 + w, 33, 251, 240); mid(120, 23, s, 251); }
    } else if (state == GAME_OVER) {
        if (passed_any) { s[0] = 0; cat(s, "YOU PASSED "); cat(s, passed_name); cat(s, "!"); mid(120, 124, s, 251); }
        else if (gap_text(s, mode, score > best_before ? score : best_before, " TO PASS ")) mid(120, 124, s, 245);
    }
}
