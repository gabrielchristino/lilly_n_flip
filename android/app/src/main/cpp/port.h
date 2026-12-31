#ifndef PORT_H
#define PORT_H
/* Nucleo do jogo sem GBA: um quadro por chamada, 59,7275 vezes por segundo. */
#define PORT_MAX_W 440
#define PORT_RATE 18157
#define PORT_SAMPLES 304
void port_init(const char *save_path);
/* Largura visivel (par, 240..PORT_MAX_W): o jogo fica no centro e a lagoa continua dos lados. */
void port_width(int w);
/* rgba: largura x 160 x 4 bytes; pcm: 304 amostras de 16 bits; keys: bits KEY_* de gba.h */
void port_frame(int keys, unsigned char *rgba, short *pcm);
void port_pause(void);      /* app saiu da tela: pausa a partida */
/* Toque: os textos falam em tocar, nao em botoes de GBA. */
void port_touch(int on);
/* Idioma: o do celular (pt = 1) ate o jogador trocar no menu; a troca fica no save. */
void port_language(int pt);
int port_portuguese(void);
/* O que a tela pede agora: decide quais botoes o app mostra. */
enum { UI_TAP, UI_MENU, UI_PLAY, UI_TUTORIAL, UI_PAUSED, UI_ABOUT };
int port_ui(void);
int port_tap(int x, int y); /* toque em um ponto da tela do jogo (240x160, a parte central); 1 = fez algo */
int port_back(void);        /* botao voltar: 1 = tratado, 0 = sair do app */
/* Ranking de amigos. O app cuida da rede; o jogo desenha e pede as coisas por port_event (bits EV_*). */
enum { FRIENDS_OFF, FRIENDS_BUSY, FRIENDS_SIGNED_OUT, FRIENDS_CONSENT, FRIENDS_READY, FRIENDS_ERROR };
enum { EV_ON = 1, EV_OFF = 2, EV_SIGN_IN = 4, EV_CONSENT = 8, EV_INVITE = 16, EV_RANKING = 32, EV_REFRESH = 64, EV_ADD = 128, EV_BEST = 256, EV_RANKING_STAGES = 512 };
void port_status(int status);        /* esvazia as listas */
/* Lista de um modo (0 = Fases, 1 = Endless) e estado READY. Amigos sem o jogador, em qualquer ordem;
   who = quem acabou de passar o jogador, ou vazio (o aviso anterior fica ate ser visto). */
void port_friends(int mode, int n, const char *const *names, const int *scores, const char *who);
int port_event(void);       /* pedidos desde a ultima chamada */
int port_best(int mode);    /* recorde do jogador; 0 = nenhum */
void port_invited(void);    /* o app foi aberto por um link de amigo: pergunta no menu */
#endif
