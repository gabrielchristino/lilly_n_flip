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
/* O que a tela pede agora: decide quais botoes o app mostra. */
enum { UI_TAP, UI_MENU, UI_PLAY, UI_TUTORIAL, UI_PAUSED, UI_ABOUT };
int port_ui(void);
int port_tap(int x, int y); /* toque em um ponto da tela do jogo (240x160, a parte central); 1 = fez algo */
int port_back(void);        /* botao voltar: 1 = tratado, 0 = sair do app */
#endif
