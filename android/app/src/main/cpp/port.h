#ifndef PORT_H
#define PORT_H
/* Nucleo do jogo sem GBA: um quadro por chamada, 59,7275 vezes por segundo. */
#define PORT_W 240
#define PORT_H_PX 160
#define PORT_RATE 18157
#define PORT_SAMPLES 304
void port_init(const char *save_path);
/* rgba: 240x160x4 bytes; pcm: 304 amostras de 16 bits; keys: bits KEY_* de gba.h */
void port_frame(int keys, unsigned char *rgba, short *pcm);
void port_pause(void);      /* app saiu da tela: pausa a partida */
int port_back(void);        /* botao voltar: 1 = tratado, 0 = sair do app */
#endif
