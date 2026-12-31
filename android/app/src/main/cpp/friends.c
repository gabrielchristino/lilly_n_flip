/* Ranking de amigos (so no Android). Incluido por port.c. Aqui ficam as telas; quem fala com o
   Google Play Games e Social.java, que recebe os pedidos por port_event() e devolve a lista. */
#define MAX_FRIENDS 25
#define NAME_LEN 14
static struct { char name[NAME_LEN + 1]; int score; } friends[MAX_FRIENDS];   /* do maior para o menor, sem o jogador */
static int friend_count, friend_status = FRIENDS_OFF;
static char news[NAME_LEN + 1];                      /* quem passou o jogador desde a ultima visita */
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
void port_friends(int status, int n, const char *const *names, const int *scores, const char *who) {
    friend_status = status;
    friend_count = 0;
    for (int i = 0; i < n && friend_count < MAX_FRIENDS; i++) {
        if (scores[i] <= 0) continue;
        int v = scores[i] > 99999 ? 99999 : scores[i], k = friend_count++;
        for (; k && friends[k - 1].score < v; k--) friends[k] = friends[k - 1];
        copy_name(friends[k].name, names[i]); friends[k].score = v;
        if (!friends[k].name[0]) copy_name(friends[k].name, "FRIEND");
    }
    copy_name(news, who);
}
int port_event(void) { int e = events; events = 0; return e; }
int port_best(void) { return save.endless_best; }
void port_invited(void) { invited = 1; }

static void open_gate(int act) {                     /* convites e login so com um adulto */
    screen = SC_GATE; gate_for = act; gate_digit = 0;
    gate_a = 6 + rnd(4); gate_b = 6 + rnd(4);        /* resposta sempre com dois digitos */
}
static void open_list(void) {
    screen = SC_LIST; news[0] = 0;
    if (friend_status != FRIENDS_OFF && friend_status != FRIENDS_BUSY) events |= EV_REFRESH;
}
static const char *next_friend(int points, int *gap) {      /* o amigo mais perto, acima de points */
    for (int i = friend_count - 1; i >= 0; i--) if (friends[i].score > points) { *gap = friends[i].score - points; return friends[i].name; }
    return 0;
}

/* --- botoes: a mesma lista desenha e recebe o toque --- */
enum { AC_BACK = 1, AC_ON, AC_OFF, AC_SIGN_IN, AC_CONSENT, AC_INVITE, AC_RANKING, AC_RETRY, AC_DIGIT };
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
        case AC_RANKING: events |= EV_RANKING; break;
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
    if (state == PLAYING && mode == MODE_ENDLESS) {
        if (was != PLAYING || score < last_score) { best_before = save.endless_best; passed_timer = passed_any = last_score = 0; }
        if (score > last_score) {
            for (int i = 0; i < friend_count; i++)
                if (friends[i].score < score && friends[i].score >= last_score && friends[i].score >= best_before) {
                    copy_name(passed_name, friends[i].name); passed_timer = 150; passed_any = 1; break;
                }
            last_score = score;
        }
        if (passed_timer && !paused) passed_timer--;
    }
    if (state == GAME_OVER && was != GAME_OVER && new_endless_best) { events |= EV_BEST; news[0] = 0; }
    was = state;
}

/* --- desenho --- */
static void mid(int x, int y, const char *s, int c) { text(x - text_width(s) / 2, y, s, c); }
static int gap_text(char *s, int points, const char *after) {        /* "50" + after + nome */
    int gap;
    const char *who = next_friend(points, &gap);
    if (!who) return 0;
    number(s, gap, 1); cat(s, after); cat(s, who);
    return 1;
}
static void draw_ranking(void) {
    int total = friend_count + 1, me = 0, best = save.endless_best;
    while (me < friend_count && friends[me].score >= best) me++;
    int first = me - 3;                              /* 5 linhas, com o jogador sempre a vista */
    if (first > total - 5) first = total - 5;
    if (first < 0) first = 0;
    for (int i = 0; i < 5 && first + i < total; i++) {
        int k = first + i, mine = k == me, y = 34 + i * 16, v = mine ? best : friends[k < me ? k : k - 1].score;
        char s[12];
        if (mine) frame(20, y - 4, 220, y + 10, 245, 243);
        number(s, k + 1, 1); text(26, y, s, 252);
        if (mine) text(44, y, "YOU", 252); else (text)(44, y, friends[k < me ? k : k - 1].name, 245);    /* nome nao se traduz */
        number(s, v, 1); text(214 - text_width(s), y, s, mine ? 252 : 245);
    }
    char s[48];
    if (!friend_count) mid(120, 118, "INVITE A FRIEND TO COMPETE!", 251);
    else if (gap_text(s, best, " POINTS TO PASS ")) mid(120, 118, s, 251);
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
        char s[24] = "GROWN-UPS: ";
        const char *title = gate_for == AC_ON ? "TURN ON THE FRIENDS RANKING" : gate_for == AC_INVITE ? "INVITE A FRIEND" : "FRIEND INVITE";
        const char *l1 = gate_for == AC_ON ? "FRIENDS WILL SEE YOUR PLAY" : gate_for == AC_INVITE ? "ANYONE WITH YOUR LINK SEES" : "SOMEONE SENT YOU A LINK";
        const char *l2 = gate_for == AC_ON ? "GAMES NAME AND BEST SCORE" : gate_for == AC_INVITE ? "YOUR PLAY GAMES NAME" : "TO BECOME FRIENDS";
        mid(120, 10, title, 252);
        mid(120, 25, l1, 245); mid(120, 35, l2, 245);
        mid(120, 50, "ONLY ADD PEOPLE YOU KNOW", 251);
        number(s + 11, gate_a, 1); cat(s, " X "); number(s + 15, gate_b, 1); cat(s, " :");
        text(162 - text_width(s), 70, s, 252);
        frame(166, 65, 186, 81, 252, 243);
        if (gate_digit) { number(s, gate_digit, 1); text(170, 70, s, 252); }
        if (gate_errors) text(194, 70, "OOPS", 239);
    } else {
        text(22, 12, "FRIENDS - ENDLESS", 252);
        if (friend_status == FRIENDS_READY) draw_ranking();
        else for (int i = 0; i < 3; i++) mid(120, 56 + i * 14, help[friend_status][i], i == 2 ? 2 : 245);
    }
    int n = friend_buttons(b);
    for (int i = 0; i < n; i++) {
        int off = b[i].act == AC_OFF;
        frame(b[i].x0, b[i].y0, b[i].x1, b[i].y1, off ? 2 : 252, off ? 240 : 245);
        mid((b[i].x0 + b[i].x1) / 2 + 1, (b[i].y0 + b[i].y1) / 2 - 3, b[i].s, off ? 2 : 0);
    }
}
static void draw_race(void) {                        /* por cima da partida, do menu e do fim */
    char s[48];
    if (state == MENU && news[0] && touch_mode) {
        s[0] = 0; cat(s, news); cat(s, " PASSED YOU!");
        int w = text_width(s) / 2 + 6;
        frame(120 - w, 135, 120 + w, 147, 251, 240); mid(120, 138, s, (ticks / 16) & 1 ? 251 : 252);
    }
    if (mode != MODE_ENDLESS || !friend_count) return;
    if (state == PLAYING && !paused && alive == 1 && !tut_step && phase == PH_NORMAL) {
        int gap, from = score > best_before ? score : best_before - 1;
        const char *who = next_friend(from, &gap);
        s[0] = 0;
        if (passed_timer) { cat(s, "YOU PASSED "); cat(s, passed_name); cat(s, "!"); }
        else if (who && (gap += from - score) <= 100) { cat(s, who); cat(s, ": "); int n = cat(s, ""); number(s + n, gap, 1); cat(s, " TO GO"); }
        if (s[0]) { int w = text_width(s) / 2 + 6; frame(120 - w, 19, 120 + w, 33, 251, 240); mid(120, 23, s, 251); }
    } else if (state == GAME_OVER) {
        if (passed_any) { s[0] = 0; cat(s, "YOU PASSED "); cat(s, passed_name); cat(s, "!"); mid(120, 124, s, 251); }
        else if (gap_text(s, score > best_before ? score : best_before, " TO PASS ")) mid(120, 124, s, 245);
    }
}
