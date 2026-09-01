#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <conio.h>
#include <dos.h>
#include <sys/nearptr.h>
#include <time.h>
#include <math.h>

unsigned char *tela_vga = NULL;
static unsigned char buffer_tela[64000];

/* --- ESTADOS DO JOGO --- */
int estado_jogo = 0; /* 0 = Menu Inicial, 1 = Jogando */

/* --- CONFIGURACOES DO MENU E CORES --- */
int cor_sapo_escolhida = 0; /* 0 = Verde (Clássico), 1 = Rosa */

typedef struct {
    char nome[4];
    int pontuacao;
} Recorde;

Recorde ranking[5] = {
    {"ABC", 120},
    {"XYZ", 90},
    {"PRO", 60},
    {"DEV", 30},
    {"DOS", 10}
};

/* --- CONFIGURACOES DO JOGO --- */
int pontuacao = 0;
int vida = 5;
int sapo_vivo = 1;

/* --- CONFIGURACOES DO SAPO --- */
float sapo_x = 160.0;
float sapo_y = 127.0;
float sapo_vel_x = 0.0;
float sapo_vel_y = 0.0;
int sapo_no_chao = 1;
int sapo_atordoado_timer = 0;
int sapo_direcao = 1;

/* --- MECANICA DA LINGUA --- */
int lingua_ativa = 0;
int lingua_timer = 0;
int lingua_alvo_x = 0;
int lingua_alvo_y = 0;
int lingua_cooldown = 0;

/* --- FISICA DA VITORIA-REGIA --- */
float folha_inclinacao = 5.0;
float folha_velocidade = 0.0;
float comprimento_folha = 130.0;

/* --- INIMIGOS E COLETAVEIS --- */
typedef struct
{
    float x;
    float y;
    float velocidade;
    int ativo;
} ObjetoSubidaQueda;

ObjetoSubidaQueda tronco_atual;
ObjetoSubidaQueda mosca_atual;
float mosca_tempo_voo = 0.0;

/* ARRAYS DE SUPORTE DO PREENCHEDOR DE POLIGONOS */
static int left_x[200];
static int right_x[200];

static int vx_temp[10];
static int vy_temp[10];

/* Matriz de fontes para o HUD inferior */
static unsigned char fontes_letras[37][5] = {
    {0x07, 0x05, 0x05, 0x05, 0x07}, /* 0 */
    {0x02, 0x02, 0x02, 0x02, 0x02}, /* 1 */
    {0x07, 0x01, 0x07, 0x04, 0x07}, /* 2 */
    {0x07, 0x01, 0x07, 0x01, 0x07}, /* 3 */
    {0x05, 0x05, 0x07, 0x01, 0x01}, /* 4 */
    {0x07, 0x04, 0x07, 0x01, 0x07}, /* 5 */
    {0x07, 0x04, 0x07, 0x05, 0x07}, /* 6 */
    {0x07, 0x01, 0x01, 0x01, 0x01}, /* 7 */
    {0x07, 0x05, 0x07, 0x05, 0x07}, /* 8 */
    {0x07, 0x05, 0x07, 0x01, 0x07}, /* 9 */
    /* Letras A-Z (Índices 10 a 35) */
    {0x02, 0x05, 0x07, 0x05, 0x05}, /* A (10) */
    {0x06, 0x05, 0x06, 0x05, 0x06}, /* B (11) */
    {0x03, 0x04, 0x04, 0x04, 0x03}, /* C (12) */
    {0x06, 0x05, 0x05, 0x05, 0x06}, /* D (13) */
    {0x07, 0x04, 0x06, 0x04, 0x07}, /* E (14) */
    {0x07, 0x04, 0x06, 0x04, 0x04}, /* F (15) */
    {0x03, 0x04, 0x05, 0x05, 0x03}, /* G (16) */
    {0x05, 0x05, 0x07, 0x05, 0x05}, /* H (17) */
    {0x07, 0x02, 0x02, 0x02, 0x07}, /* I (18) */
    {0x01, 0x01, 0x01, 0x05, 0x02}, /* J (19) */
    {0x05, 0x05, 0x06, 0x05, 0x05}, /* K (20) */
    {0x04, 0x04, 0x04, 0x04, 0x07}, /* L (21) */
    {0x05, 0x07, 0x05, 0x05, 0x05}, /* M (22) */
    {0x05, 0x07, 0x05, 0x05, 0x05}, /* N (23) */
    {0x02, 0x05, 0x05, 0x05, 0x02}, /* O (24) */
    {0x06, 0x05, 0x06, 0x04, 0x04}, /* P (25) */
    {0x02, 0x05, 0x05, 0x06, 0x03}, /* Q (26) */
    {0x06, 0x05, 0x06, 0x05, 0x05}, /* R (27) */
    {0x03, 0x04, 0x02, 0x01, 0x06}, /* S (28) */
    {0x07, 0x02, 0x02, 0x02, 0x02}, /* T (29) */
    {0x05, 0x05, 0x05, 0x05, 0x02}, /* U (30) */
    {0x05, 0x05, 0x05, 0x02, 0x02}, /* V (31) */
    {0x05, 0x05, 0x05, 0x07, 0x05}, /* W (32) */
    {0x05, 0x05, 0x02, 0x05, 0x05}, /* X (33) */
    {0x05, 0x05, 0x02, 0x02, 0x02}, /* Y (34) */
    {0x07, 0x01, 0x02, 0x04, 0x07}, /* Z (35) */
    {0x02, 0x05, 0x02, 0x05, 0x06}  /* & (36) */
};

/* Matriz 5x7 pixels para o novo estilo de fonte encorpada do menu */
static unsigned char fontes_5x7[][7] = {
    /* 0 */ {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E},
    /* 1 */ {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},
    /* 2 */ {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F},
    /* 3 */ {0x0E, 0x11, 0x01, 0x06, 0x01, 0x11, 0x0E},
    /* 4 */ {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02},
    /* 5 */ {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},
    /* 6 */ {0x0E, 0x10, 0x1E, 0x11, 0x11, 0x11, 0x0E},
    /* 7 */ {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},
    /* 8 */ {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E},
    /* 9 */ {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x11, 0x0E},
    /* A */ {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},
    /* B */ {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E},
    /* C */ {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E},
    /* D */ {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E},
    /* E */ {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F},
    /* F */ {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10},
    /* G */ {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F},
    /* H */ {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},
    /* I */ {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E},
    /* J */ {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C},
    /* K */ {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11},
    /* L */ {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F},
    /* M */ {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11},
    /* N */ {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11},
    /* O */ {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},
    /* P */ {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10},
    /* Q */ {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D},
    /* R */ {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11},
    /* S */ {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E},
    /* T */ {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},
    /* U */ {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},
    /* V */ {0x11, 0x11, 0x11, 0x11, 0x0A, 0x0A, 0x04},
    /* W */ {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11},
    /* X */ {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11},
    /* Y */ {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04},
    /* Z */ {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F},
    /* & */ {0x0C, 0x12, 0x12, 0x0C, 0x15, 0x12, 0x0D}  /* & */
};

void definir_cor_vga(int indice, int r, int g, int b)
{
    if (r < 0) r = 0; if (r > 63) r = 63;
    if (g < 0) g = 0; if (g > 63) g = 63;
    if (b < 0) b = 0; if (b > 63) b = 63;

    outportb(0x03C8, indice);
    outportb(0x03C9, r);
    outportb(0x03C9, g);
    outportb(0x03C9, b);
}

void configurar_paleta_matriz_16x16()
{
    int i;
    for (i = 0; i < 256; i++) {
        definir_cor_vga(i, 0, 0, 0);
    }
    
    definir_cor_vga(1, 63, 63, 63);
    definir_cor_vga(2, 20, 20, 20);

    /* LUA */
    definir_cor_vga(131, 35, 40, 50);
    definir_cor_vga(132, 40, 45, 50);
    definir_cor_vga(133, 50, 55, 63);

    definir_cor_vga(200, 48, 32, 16);
    definir_cor_vga(201, 38, 24, 11);
    definir_cor_vga(202, 30, 18, 8);
    definir_cor_vga(203, 22, 13, 5);

    definir_cor_vga(204, 12, 45, 15);
    definir_cor_vga(205, 8,  32, 10);
    definir_cor_vga(206, 4,  20, 6);
    definir_cor_vga(207, 35, 55, 20);
    
    /* CÉU E ÁGUA */
    definir_cor_vga(239, 60, 15, 25);
    definir_cor_vga(240, 0,  4,  12);
    definir_cor_vga(241, 0,  8,  22);
    definir_cor_vga(242, 0, 13,  32);
    definir_cor_vga(243, 0, 19,  44);
    definir_cor_vga(244, 2, 26,  55);

    /* NOVOS TONS DE ROSA PARA A LÓTUS */
    definir_cor_vga(215, 63, 30, 50);
    definir_cor_vga(216, 52, 18, 42);
    definir_cor_vga(217, 38, 8,  30);
    
    /* VITÓRIA-RÉGIA */
    definir_cor_vga(220, 25, 42, 18);
    definir_cor_vga(221, 20, 35, 15);
    definir_cor_vga(222, 15, 28, 12);
    definir_cor_vga(223, 10, 22, 8);
    definir_cor_vga(245, 20, 48, 10);
    definir_cor_vga(246, 5, 30, 5);

    /* SAPO ROSA / MAGENTA */
    definir_cor_vga(225, 55, 10, 45);
    definir_cor_vga(226, 42, 5, 32);
    definir_cor_vga(227, 25, 0, 18);
    definir_cor_vga(228, 60, 30, 50);
    
    /* SAPO LOW-POLY */
    definir_cor_vga(230, 10, 55, 20);
    definir_cor_vga(231, 5, 42, 15);
    definir_cor_vga(232, 0, 25, 8);
    definir_cor_vga(233, 35, 50, 15);
    
    /* TRONCO */
    definir_cor_vga(235, 55, 35, 15);
    definir_cor_vga(236, 45, 25, 10);
    definir_cor_vga(237, 35, 15, 5);
    definir_cor_vga(238, 25, 10, 5);
    
    /* OUTROS */
    definir_cor_vga(249, 60, 10, 40);
    definir_cor_vga(252, 10, 60, 10);
}

void desenhar_caractere(int x, int y, char c, unsigned char cor)
{
    int idx = -1;
    if (c >= '0' && c <= '9') idx = c - '0';
    else if (c >= 'A' && c <= 'Z') idx = 10 + (c - 'A');
    else if (c >= 'a' && c <= 'z') idx = 10 + (c - 'a');
    else if (c == '&') idx = 36;

    if (idx < 0 || idx >= 37) return;

    int row, col;
    for (row = 0; row < 5; row++)
    {
        unsigned char bits = fontes_letras[idx][row];
        for (col = 0; col < 3; col++)
        {
            if ((bits >> (2 - col)) & 1)
            {
                int px_dig = x + col, py_dig = y + row;
                if (px_dig >= 0 && px_dig < 320 && py_dig >= 0 && py_dig < 200)
                    buffer_tela[(py_dig * 320) + px_dig] = cor;
            }
        }
    }
}

void desenhar_texto(int x, int y, const char *str, unsigned char cor)
{
    int i = 0;
    while (str[i] != '\0')
    {
        desenhar_caractere(x + (i * 6), y, str[i], cor);
        i++;
    }
}

void desenhar_caractere_5x7(int x, int y, char c, unsigned char cor)
{
    int idx = -1;
    if (c >= '0' && c <= '9') idx = c - '0';
    else if (c >= 'A' && c <= 'Z') idx = 10 + (c - 'A');
    else if (c >= 'a' && c <= 'z') idx = 10 + (c - 'a');
    else if (c == '&') idx = 36;

    if (idx < 0 || idx >= 37) return;

    int row, col;
    for (row = 0; row < 7; row++)
    {
        unsigned char bits = fontes_5x7[idx][row];
        for (col = 0; col < 5; col++)
        {
            if ((bits >> (4 - col)) & 1)
            {
                int px_dig = x + col, py_dig = y + row;
                if (px_dig >= 0 && px_dig < 320 && py_dig >= 0 && py_dig < 200)
                    buffer_tela[(py_dig * 320) + px_dig] = cor;
            }
        }
    }
}

void desenhar_texto_5x7(int x, int y, const char *str, unsigned char cor)
{
    int i = 0;
    while (str[i] != '\0')
    {
        desenhar_caractere_5x7(x + (i * 6), y, str[i], cor);
        i++;
    }
}

void abrir_graficos()
{
    if (__djgpp_nearptr_enable() == 0)
    {
        printf("Erro critico: Sem acesso a memoria fisica.\n");
        exit(1);
    }
    tela_vga = (unsigned char *)(__djgpp_conventional_base + 0xA0000);
    __asm__ __volatile__("int $0x10" : : "a"(0x0013));
    srand(time(NULL));
    configurar_paleta_matriz_16x16();

    tronco_atual.x = 220;
    tronco_atual.y = 20;
    tronco_atual.velocidade = 1.8;
    tronco_atual.ativo = 1;
    mosca_atual.x = 200;
    mosca_atual.y = 40;
    mosca_atual.velocidade = 1.2;
    mosca_atual.ativo = 1;
}

void fechar_graficos()
{
    __asm__ __volatile__("int $0x10" : : "a"(0x0003));
    __djgpp_nearptr_disable();
}

void desenhar_poligono(int *vx, int *vy, int n, unsigned char cor)
{
    int min_y = 200, max_y = 0, i, y;
    for (i = 0; i < n; i++)
    {
        if (vy[i] < min_y) min_y = vy[i];
        if (vy[i] > max_y) max_y = vy[i];
    }
    if (min_y < 0) min_y = 0;
    if (max_y >= 200) max_y = 199;
    if (min_y > max_y) return;

    for (y = min_y; y <= max_y; y++)
    {
        left_x[y] = 320;
        right_x[y] = -1;
    }

    for (i = 0; i < n; i++)
    {
        int next = (i + 1) % n;
        int x1 = vx[i], y1 = vy[i];
        int x2 = vx[next], y2 = vy[next];
        if (y1 == y2) continue;
        if (y1 > y2)
        {
            int tx = x1; x1 = x2; x2 = tx;
            int ty = y1; y1 = y2; y2 = ty;
        }
        for (y = y1; y <= y2; y++)
        {
            if (y >= 0 && y < 200)
            {
                int x = x1 + (x2 - x1) * (y - y1) / (y2 - y1);
                if (x < left_x[y]) left_x[y] = x;
                if (x > right_x[y]) right_x[y] = x;
            }
        }
    }

    for (y = min_y; y <= max_y; y++)
    {
        int xs = left_x[y], xe = right_x[y];
        if (xs < 0) xs = 0;
        if (xe >= 320) xe = 319;
        for (i = xs; i <= xe; i++)
            buffer_tela[(y * 320) + i] = cor;
    }
}

void desenhar_linha(int x0, int y0, int x1, int y1, unsigned char cor)
{
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, e2;
    while (1)
    {
        if (x0 >= 0 && x0 < 320 && y0 >= 0 && y0 < 200)
            buffer_tela[(y0 * 320) + x0] = cor;
        if (x0 == x1 && y0 == y1)
            break;
        e2 = 2 * err;
        if (e2 >= dy)
        {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx)
        {
            err += dx;
            y0 += sy;
        }
    }
}

void atualizar_jogo()
{
    if (sapo_no_chao)
        folha_velocidade += (sapo_x - 160.0) * 0.0008;
    folha_inclinacao += folha_velocidade;
    folha_velocidade *= 0.85;

    if (folha_inclinacao > 12.0) folha_inclinacao = 12.0;
    if (folha_inclinacao < -12.0) folha_inclinacao = -12.0;

    float fat_y = folha_inclinacao * 0.06;
    int altura_folha_sapo = 142 + (int)((sapo_x - 160) * fat_y);

    if (!sapo_no_chao)
    {
        sapo_vel_y += 0.32;
        sapo_x += sapo_vel_x;
        sapo_y += sapo_vel_y;
        if (sapo_vel_y > 0 && sapo_y >= altura_folha_sapo)
        {
            sapo_y = altura_folha_sapo;
            sapo_no_chao = 1;
            sapo_vel_y = 0;
            sapo_vel_x = 0;
            folha_velocidade += (sapo_x - 160.0) * 0.015;
        }
    }
    else
    {
        sapo_y = altura_folha_sapo;
        sapo_x += folha_inclinacao * 0.04;
    }

    if (sapo_atordoado_timer > 0) sapo_atordoado_timer--;
    
    if (lingua_ativa)
    {
        lingua_timer--;
        if (lingua_timer <= 0) lingua_ativa = 0;
    }
    if (lingua_cooldown > 0) lingua_cooldown--;

    int limite_esq = 160 - (int)(comprimento_folha / 2) + 15;
    int limite_dir = 160 + (int)(comprimento_folha / 2) - 15;
    if (sapo_x < limite_esq) sapo_x = limite_esq;
    if (sapo_x > limite_dir) sapo_x = limite_dir;

    if (mosca_atual.ativo)
    {
        mosca_tempo_voo += 0.15;
        mosca_atual.x += mosca_atual.velocidade;
        mosca_atual.y += sin(mosca_tempo_voo) * 0.6;
        if (mosca_atual.x < 10 || mosca_atual.x > 310)
            mosca_atual.velocidade = -mosca_atual.velocidade;
    }

    if (tronco_atual.ativo)
    {
        tronco_atual.y += tronco_atual.velocidade;
        int alt_tr = 142 + (int)((tronco_atual.x - 160) * fat_y);

        if (tronco_atual.y >= sapo_y - 15 && tronco_atual.y <= sapo_y)
        {
            if (sapo_x >= (tronco_atual.x - 45 - 6) && sapo_x <= (tronco_atual.x + 8 + 6))
            {
                sapo_atordoado_timer = 90;
                tronco_atual.x = 80 + (rand() % 160);
                tronco_atual.y = 0;
                vida--;
                if (vida <= 0) sapo_vivo = 0;
            }
        }
        if (tronco_atual.y >= alt_tr - 4 && tronco_atual.y <= alt_tr + 4)
        {
            if (tronco_atual.x >= 160 - (comprimento_folha / 2) && tronco_atual.x <= 160 + (comprimento_folha / 2))
            {
                folha_velocidade += (tronco_atual.x - 160.0) * 0.05;
                tronco_atual.x = 80 + (rand() % 160);
                tronco_atual.y = 0;
                tronco_atual.velocidade += 0.15;
            }
        }
        if (tronco_atual.y > 185)
        {
            tronco_atual.x = 80 + (rand() % 160);
            tronco_atual.y = 0;
        }
    }
    if (sapo_no_chao && (folha_inclinacao >= 11.5 || folha_inclinacao <= -11.5))
    {
        vida--; 
        
        if (vida <= 0)
        {
            sapo_vivo = 0;
        }
        else
        {
            folha_inclinacao = 0.0;
            folha_velocidade = 0.0;
            sapo_x = 150.0;
            sapo_y = 127.0;
            sapo_vel_x = 0.0;
            sapo_vel_y = 0.0;
            sapo_no_chao = 1;
            sapo_atordoado_timer = 50; 
            tronco_atual.y = -50; 
        }
    }
}

void desenhar_lotus(int cx, int cy)
{
    vx_temp[0] = cx;      vy_temp[0] = cy - 16; 
    vx_temp[1] = cx + 5;  vy_temp[1] = cy - 2;      
    vx_temp[2] = cx - 5;  vy_temp[2] = cy - 2;      
    desenhar_poligono(vx_temp, vy_temp, 3, 215);

    vx_temp[0] = cx - 7;  vy_temp[0] = cy - 13; 
    vx_temp[1] = cx + 5;  vy_temp[1] = cy - 2;      
    vx_temp[2] = cx - 5;  vy_temp[2] = cy - 2;      
    desenhar_poligono(vx_temp, vy_temp, 3, 216);

    vx_temp[0] = cx + 7;  vy_temp[0] = cy - 13; 
    vx_temp[1] = cx + 5;  vy_temp[1] = cy - 2;      
    vx_temp[2] = cx - 5;  vy_temp[2] = cy - 2;      
    desenhar_poligono(vx_temp, vy_temp, 3, 217);

    vx_temp[0] = cx - 13; vy_temp[0] = cy - 8; 
    vx_temp[1] = cx + 5;  vy_temp[1] = cy;
    vx_temp[2] = cx + 4;  vy_temp[2] = cy - 4;
    vx_temp[3] = cx - 10; vy_temp[3] = cy - 2;
    desenhar_poligono(vx_temp, vy_temp, 4, 215);

    vx_temp[0] = cx + 13; vy_temp[0] = cy - 8; 
    vx_temp[1] = cx + 10; vy_temp[1] = cy - 2;
    vx_temp[2] = cx - 5;  vy_temp[2] = cy;
    vx_temp[3] = cx - 4;  vy_temp[3] = cy - 4;
    desenhar_poligono(vx_temp, vy_temp, 4, 216);

    vx_temp[0] = cx;      vy_temp[0] = cy - 10; 
    vx_temp[1] = cx + 5;  vy_temp[1] = cy;      
    vx_temp[2] = cx - 5;  vy_temp[2] = cy;      
    desenhar_poligono(vx_temp, vy_temp, 3, 217);
}

/* --- NOVA FUNÇÃO GENÉRICA PARA A VITÓRIA RÉGIA --- */
void desenhar_vitoria_regia(int cx, int cy, int *f_ext_x, int *f_ext_z, unsigned char *cores_fatias, float fat_y, int espessura)
{
    int fatia, i;
    for (fatia = 0; fatia < 8; fatia++)
    {
        int proxima_fatia = (fatia + 1) % 8;
        int centro_x = cx;
        int centro_y = cy + (int)((centro_x - cx) * fat_y);

        int ax = cx + f_ext_x[fatia];
        int ay = cy + (int)((ax - cx) * fat_y) + f_ext_z[fatia];

        int bx = cx + f_ext_x[proxima_fatia];
        int by = cy + (int)((bx - cx) * fat_y) + f_ext_z[proxima_fatia];

        if (fatia == 3)
        {
            int entalhe_x = centro_x + (ax - centro_x) * 65 / 100;
            int entalhe_y = centro_y + (ay - centro_y) * 65 / 100;
            
            vx_temp[0] = centro_x; vy_temp[0] = centro_y;
            vx_temp[1] = entalhe_x; vy_temp[1] = entalhe_y;
            vx_temp[2] = bx;       vy_temp[2] = by;
            desenhar_poligono(vx_temp, vy_temp, 3, cores_fatias[fatia]);
            continue;
        }

        vx_temp[0] = centro_x; vy_temp[0] = centro_y;
        vx_temp[1] = ax;       vy_temp[1] = ay;
        vx_temp[2] = bx;       vy_temp[2] = by;
        desenhar_poligono(vx_temp, vy_temp, 3, cores_fatias[fatia]);
    }

    for (i = 0; i < 8; i++)
    {
        if (i == 3) continue;

        int next = (i + 1) % 8;
        int ax = cx + f_ext_x[i];
        int ay = cy + (int)((ax - cx) * fat_y) + f_ext_z[i];
        int bx = cx + f_ext_x[next];
        int by = cy + (int)((bx - cx) * fat_y) + f_ext_z[next];

        vx_temp[0] = ax;    vx_temp[1] = bx; 
        vx_temp[2] = bx;    vx_temp[3] = ax;
        vy_temp[0] = ay;    vy_temp[1] = by; 
        vy_temp[2] = by - espessura; vy_temp[3] = ay - espessura; 
        desenhar_poligono(vx_temp, vy_temp, 4, 223);
    }
    
}

void desenhar_mini_vitoria_regia(int l_cx, int l_cy)
{
    int mini_ext_x[8] = {  0,   12,   16,   12,    0,  -12,  -16,  -12 };
    int mini_ext_z[8] = { -4,   -3,    0,    3,    4,    3,    0,   -3 };
    unsigned char mini_cores[8] = { 220, 221, 222, 221, 220, 221, 222, 221 };

    desenhar_vitoria_regia(l_cx, l_cy, mini_ext_x, mini_ext_z, mini_cores, 0.0, 2);
    desenhar_lotus(l_cx, l_cy - 2);

    // desenha um pequeno polígono para representar a água ao redor da vitória-régia
    vx_temp[0] = l_cx - 12; vy_temp[0] = l_cy + 4;
    vx_temp[1] = l_cx + 12; vy_temp[1] = l_cy + 4;
    vx_temp[2] = l_cx + 12; vy_temp[2] = l_cy + 8;
    vx_temp[3] = l_cx - 12; vy_temp[3] = l_cy + 8;
    desenhar_poligono(vx_temp, vy_temp, 4, 241);
}

/* --- NOVA FUNÇÃO GENÉRICA PARA O TRONCO --- */
void desenhar_tronco(int tx, int ty)
{
    int dx[6], dy[6], ex[6], ey[6];
    int comp = 45, i;

    dx[0] = tx;     dy[0] = ty - 12;
    dx[1] = tx - 6; dy[1] = ty - 6;
    dx[2] = tx - 6; dy[2] = ty + 2;
    dx[3] = tx;     dy[3] = ty + 8;
    dx[4] = tx + 8; dy[4] = ty + 2;
    dx[5] = tx + 8; dy[5] = ty - 6;

    for (i = 0; i < 6; i++)
    {
        ex[i] = dx[i] - comp;
        ey[i] = dy[i];
    }
    
    desenhar_poligono(ex, ey, 6, 238); 
    
    vx_temp[0] = ex[0]; vx_temp[1] = dx[0]; vx_temp[2] = dx[1]; vx_temp[3] = ex[1];
    vy_temp[0] = ey[0]; vy_temp[1] = dy[0]; vy_temp[2] = dy[1]; vy_temp[3] = ey[1];
    desenhar_poligono(vx_temp, vy_temp, 4, 236); 

    vx_temp[0] = ex[1]; vx_temp[1] = dx[1]; vx_temp[2] = dx[2]; vx_temp[3] = ex[2];
    vy_temp[0] = ey[1]; vy_temp[1] = dy[1]; vy_temp[2] = dy[2]; vy_temp[3] = ey[2];
    desenhar_poligono(vx_temp, vy_temp, 4, 237); 

    vx_temp[0] = ex[2]; vx_temp[1] = dx[2]; vx_temp[2] = dx[3]; vx_temp[3] = ex[3];
    vy_temp[0] = ey[2]; vy_temp[1] = dy[2]; vy_temp[2] = dy[3]; vy_temp[3] = ey[3];
    desenhar_poligono(vx_temp, vy_temp, 4, 238); 

    desenhar_poligono(dx, dy, 6, 235);
}

/* --- NOVA FUNÇÃO GENÉRICA PARA O SAPO --- */
void desenhar_sapo(int sx, int sy, float escala, int direcao, unsigned char c_topo, unsigned char c_lado, unsigned char c_sombra, unsigned char c_papo)
{
    #define VX(val) (sx + (int)((val) * escala * direcao)) 
    #define VY(val) (sy + (int)((val) * escala))

    vx_temp[0] = VX(-34); vy_temp[0] = VY(-4);
    vx_temp[1] = VX(5);   vy_temp[1] = VY(-10);
    vx_temp[2] = VX(-15); vy_temp[2] = VY(6);
    desenhar_poligono(vx_temp, vy_temp, 3, c_sombra); 

    vx_temp[0] = VX(11); vy_temp[0] = VY(0);
    vx_temp[1] = VX(18); vy_temp[1] = VY(-3);
    vx_temp[2] = VX(30); vy_temp[2] = VY(7);
    vx_temp[3] = VX(30); vy_temp[3] = VY(12);
    desenhar_poligono(vx_temp, vy_temp, 4, c_lado); 

    vx_temp[0] = VX(11); vy_temp[0] = VY(6);
    vx_temp[1] = VX(11); vy_temp[1] = VY(0);
    vx_temp[2] = VX(30); vy_temp[2] = VY(12);
    desenhar_poligono(vx_temp, vy_temp, 3, c_sombra); 

    vx_temp[0] = VX(5);  vy_temp[0] = VY(-10);
    vx_temp[1] = VX(30); vy_temp[1] = VY(-14);
    vx_temp[2] = VX(15); vy_temp[2] = VY(0);
    vx_temp[3] = VX(-15);vy_temp[3] = VY(6);
    desenhar_poligono(vx_temp, vy_temp, 4, c_papo); 

    vx_temp[0] = VX(25); vy_temp[0] = VY(5);
    vx_temp[1] = VX(25); vy_temp[1] = VY(10);
    vx_temp[2] = VX(30); vy_temp[2] = VY(12);
    vx_temp[3] = VX(40); vy_temp[3] = VY(5);
    desenhar_poligono(vx_temp, vy_temp, 4, c_topo); 

    vx_temp[0] = VX(5);  vy_temp[0] = VY(-10);
    vx_temp[1] = VX(-34);vy_temp[1] = VY(-4);
    vx_temp[2] = VX(-24);vy_temp[2] = VY(-20);
    vx_temp[3] = VX(0);  vy_temp[3] = VY(-28);
    desenhar_poligono(vx_temp, vy_temp, 4, c_lado); 

    /* Olhos pt 1 */
    vx_temp[0] = VX(17.5); vy_temp[0] = VY(-37.0);
    vx_temp[1] = VX(22.5); vy_temp[1] = VY(-35.5);
    vx_temp[2] = VX(24.5); vy_temp[2] = VY(-30.0);
    vx_temp[3] = VX(22.5); vy_temp[3] = VY(-24.5);
    vx_temp[4] = VX(17.5); vy_temp[4] = VY(-23.0);
    vx_temp[5] = VX(12.5); vy_temp[5] = VY(-24.5);
    vx_temp[6] = VX(10.5); vy_temp[6] = VY(-30.0);
    vx_temp[7] = VX(12.5); vy_temp[7] = VY(-35.5);
    desenhar_poligono(vx_temp, vy_temp, 8, 0); 

    vx_temp[0] = VX(19.0); vy_temp[0] = VY(-35.0);
    vx_temp[1] = VX(22.5); vy_temp[1] = VY(-34.0);
    vx_temp[2] = VX(24.0); vy_temp[2] = VY(-30.0);
    vx_temp[3] = VX(22.5); vy_temp[3] = VY(-26.0);
    vx_temp[4] = VX(19.0); vy_temp[4] = VY(-25.0);
    vx_temp[5] = VX(15.5); vy_temp[5] = VY(-26.0);
    vx_temp[6] = VX(14.0); vy_temp[6] = VY(-30.0);
    vx_temp[7] = VX(15.5); vy_temp[7] = VY(-34.0);
    desenhar_poligono(vx_temp, vy_temp, 8, 1); 

    vx_temp[0] = VX(19.5); vy_temp[0] = VY(-32.5);
    vx_temp[1] = VX(21.0); vy_temp[1] = VY(-32.0);
    vx_temp[2] = VX(21.5); vy_temp[2] = VY(-30.0);
    vx_temp[3] = VX(21.0); vy_temp[3] = VY(-28.0);
    vx_temp[4] = VX(19.5); vy_temp[4] = VY(-27.5);
    vx_temp[5] = VX(18.0); vy_temp[5] = VY(-28.0);
    vx_temp[6] = VX(17.5); vy_temp[6] = VY(-30.0);
    vx_temp[7] = VX(18.0); vy_temp[7] = VY(-32.0);
    desenhar_poligono(vx_temp, vy_temp, 8, 0);

    vx_temp[0] = VX(5);  vy_temp[0] = VY(-10);
    vx_temp[1] = VX(30); vy_temp[1] = VY(-14);
    vx_temp[2] = VX(15); vy_temp[2] = VY(-30);
    vx_temp[3] = VX(0);  vy_temp[3] = VY(-28);
    desenhar_poligono(vx_temp, vy_temp, 4, c_lado); 

    vx_temp[0] = VX(5);  vy_temp[0] = VY(-10);
    vx_temp[1] = VX(30); vy_temp[1] = VY(-14);
    vx_temp[2] = VX(25); vy_temp[2] = VY(-20);
    vx_temp[3] = VX(17); vy_temp[3] = VY(-18);
    desenhar_poligono(vx_temp, vy_temp, 4, c_topo); 

    /* Olhos pt 2 */
    vx_temp[0] = VX(4.5);  vy_temp[0] = VY(-37.0);
    vx_temp[1] = VX(9.5);  vy_temp[1] = VY(-35.5);
    vx_temp[2] = VX(11.5); vy_temp[2] = VY(-30.0);
    vx_temp[3] = VX(9.5);  vy_temp[3] = VY(-24.5);
    vx_temp[4] = VX(4.5);  vy_temp[4] = VY(-23.0);
    vx_temp[5] = VX(-0.5); vy_temp[5] = VY(-24.5);
    vx_temp[6] = VX(-2.5); vy_temp[6] = VY(-30.0);
    vx_temp[7] = VX(-0.5); vy_temp[7] = VY(-35.5);
    desenhar_poligono(vx_temp, vy_temp, 8, 0);

    vx_temp[0] = VX(6.0);  vy_temp[0] = VY(-35.0);
    vx_temp[1] = VX(9.5);  vy_temp[1] = VY(-34.0);
    vx_temp[2] = VX(11.0); vy_temp[2] = VY(-30.0);
    vx_temp[3] = VX(9.5);  vy_temp[3] = VY(-26.0);
    vx_temp[4] = VX(6.0);  vy_temp[4] = VY(-25.0);
    vx_temp[5] = VX(2.5);  vy_temp[5] = VY(-26.0);
    vx_temp[6] = VX(1.0);  vy_temp[6] = VY(-30.0);
    vx_temp[7] = VX(2.5);  vy_temp[7] = VY(-34.0);
    desenhar_poligono(vx_temp, vy_temp, 8, 1); 

    vx_temp[0] = VX(6.5);  vy_temp[0] = VY(-32.5);
    vx_temp[1] = VX(8.0);  vy_temp[1] = VY(-32.0);
    vx_temp[2] = VX(8.5);  vy_temp[2] = VY(-30.0);
    vx_temp[3] = VX(8.0);  vy_temp[3] = VY(-28.0);
    vx_temp[4] = VX(6.5);  vy_temp[4] = VY(-27.5);
    vx_temp[5] = VX(5.0);  vy_temp[5] = VY(-28.0);
    vx_temp[6] = VX(4.5);  vy_temp[6] = VY(-30.0);
    vx_temp[7] = VX(5.0);  vy_temp[7] = VY(-32.0);
    desenhar_poligono(vx_temp, vy_temp, 8, 0);

    /* Resto das Pernas */
    vx_temp[0] = VX(-3);  vy_temp[0] = VY(-8);
    vx_temp[1] = VX(5);   vy_temp[1] = VY(-6);
    vx_temp[2] = VX(-4);  vy_temp[2] = VY(8);
    vx_temp[3] = VX(-10); vy_temp[3] = VY(14);
    desenhar_poligono(vx_temp, vy_temp, 4, c_sombra); 

    vx_temp[0] = VX(5);   vy_temp[0] = VY(-6);
    vx_temp[1] = VX(-4);  vy_temp[1] = VY(8);
    vx_temp[2] = VX(3);   vy_temp[2] = VY(5);
    desenhar_poligono(vx_temp, vy_temp, 3, c_papo); 

    vx_temp[0] = VX(-4);  vy_temp[0] = VY(8);
    vx_temp[1] = VX(3);   vy_temp[1] = VY(5);
    vx_temp[2] = VX(15);  vy_temp[2] = VY(15);
    vx_temp[3] = VX(15);  vy_temp[3] = VY(20);
    desenhar_poligono(vx_temp, vy_temp, 4, c_sombra); 

    vx_temp[0] = VX(-10); vy_temp[0] = VY(14);
    vx_temp[1] = VX(-4);  vy_temp[1] = VY(8);
    vx_temp[2] = VX(15);  vy_temp[2] = VY(20);
    desenhar_poligono(vx_temp, vy_temp, 3, c_papo); 

    vx_temp[0] = VX(15);  vy_temp[0] = VY(15);
    vx_temp[1] = VX(15);  vy_temp[1] = VY(20);
    vx_temp[2] = VX(20);  vy_temp[2] = VY(22);
    vx_temp[3] = VX(30);  vy_temp[3] = VY(15);
    desenhar_poligono(vx_temp, vy_temp, 4, c_lado); 

    vx_temp[0] = VX(-20); vy_temp[0] = VY(0);
    vx_temp[1] = VX(-25); vy_temp[1] = VY(-5);
    vx_temp[2] = VX(-45); vy_temp[2] = VY(-17);
    vx_temp[3] = VX(-50); vy_temp[3] = VY(5);
    vx_temp[4] = VX(-40); vy_temp[4] = VY(-10);
    desenhar_poligono(vx_temp, vy_temp, 5, c_papo); 

    vx_temp[0] = VX(-20); vy_temp[0] = VY(0);
    vx_temp[1] = VX(-40); vy_temp[1] = VY(0);
    vx_temp[2] = VX(-45); vy_temp[2] = VY(5);
    vx_temp[3] = VX(-50); vy_temp[3] = VY(5);
    vx_temp[4] = VX(-40); vy_temp[4] = VY(-10);
    desenhar_poligono(vx_temp, vy_temp, 5, c_lado); 

    vx_temp[0] = VX(-45); vy_temp[0] = VY(5);
    vx_temp[1] = VX(-50); vy_temp[1] = VY(5);
    vx_temp[2] = VX(-57); vy_temp[2] = VY(14);
    vx_temp[3] = VX(-45); vy_temp[3] = VY(18);
    desenhar_poligono(vx_temp, vy_temp, 4, c_sombra); 
    
    #undef VX
    #undef VY
}

void desenhar_fundo_cenario()
{
    int ry;

    /* Gradiente do Céu Suave */
    for (ry = 0; ry < 200; ry++)
    {
        unsigned char cor_ceu;
        if (ry < 30)       cor_ceu = 240;
        else if (ry < 50)  cor_ceu = 241;
        else if (ry < 60)  cor_ceu = 242;
        else if (ry < 70)  cor_ceu = 243;
        else if (ry < 75)  cor_ceu = 239;
        else if (ry < 110) cor_ceu = 244;
        else if (ry < 130) cor_ceu = 243;
        else               cor_ceu = 242;

        memset(&buffer_tela[ry * 320], cor_ceu, 320);
    }

    /* LUA LOW-POLY COMPLETA */
    int lua_cx = 275, lua_cy = 28;
    int lua_vx[12] = { 0,  12,  20,  24,  20,  12,  0, -12, -20, -24, -20, -12 };
    int lua_vy[12] = {-24, -20, -12,   0,  12,  20, 24,  20,  12,   0, -12, -20 };
    
    int f;
    for (f = 0; f < 12; f++)
    {
        int proxima = (f + 1) % 12;
        vx_temp[0] = lua_cx;                    vy_temp[0] = lua_cy;
        vx_temp[1] = lua_cx + lua_vx[f];        vy_temp[1] = lua_cy + lua_vy[f];
        vx_temp[2] = lua_cx + lua_vx[proxima];  vy_temp[2] = lua_cy + lua_vy[proxima];

        unsigned char cor_face = (f < 4) ? 131 : (f < 6) ? 132 : 133;
        desenhar_poligono(vx_temp, vy_temp, 3, cor_face);
    }

    /* PLANTAS DE BREJO / TABOAS */
    vx_temp[0] = 9; vy_temp[0] = 98; vx_temp[1] = 5; vy_temp[1] = 88;
    vx_temp[2] = 12; vy_temp[2] = 88; vx_temp[3] = 11; vy_temp[3] = 98;
    desenhar_poligono(vx_temp, vy_temp, 4, 204);

    vx_temp[0] = 5; vy_temp[0] = 86; vx_temp[1] = 11; vy_temp[1] = 78;
    vx_temp[2] = 10; vy_temp[2] = 88;
    desenhar_poligono(vx_temp, vy_temp, 3, 205);

    vx_temp[0] = 15; vy_temp[0] = 97; vx_temp[1] = 15; vy_temp[1] = 77;
    vx_temp[2] = 10; vy_temp[2] = 61; vx_temp[3] = 17; vy_temp[3] = 77;
    vx_temp[4] = 17; vy_temp[4] = 98;
    desenhar_poligono(vx_temp, vy_temp, 5, 206);

    vx_temp[0] = 17; vy_temp[0] = 96; vx_temp[1] = 18; vy_temp[1] = 76;
    vx_temp[2] = 9; vy_temp[2] = 61; vx_temp[3] = 8; vy_temp[3] = 48;
    vx_temp[4] = 11; vy_temp[4] = 61; vx_temp[5] = 19; vy_temp[5] = 76;
    vx_temp[6] = 19; vy_temp[6] = 97;
    desenhar_poligono(vx_temp, vy_temp, 7, 207);

    vx_temp[0] = 10; vy_temp[0] = 56; vx_temp[1] = 8; vy_temp[1] = 48;
    vx_temp[2] = 7; vy_temp[2] = 39; vx_temp[3] = 13; vy_temp[3] = 56;
    desenhar_poligono(vx_temp, vy_temp, 4, 200);

    vx_temp[0] = 6; vy_temp[0] = 54; vx_temp[1] = 6; vy_temp[1] = 40;
    vx_temp[2] = 2; vy_temp[2] = 53; vx_temp[3] = 6; vy_temp[3] = 60;
    desenhar_poligono(vx_temp, vy_temp, 4, 201);

    vx_temp[0] = 21; vy_temp[0] = 96; vx_temp[1] = 23; vy_temp[1] = 80;
    vx_temp[2] = 31; vy_temp[2] = 71; vx_temp[3] = 29; vy_temp[3] = 82;
    vx_temp[4] = 28; vy_temp[4] = 96;
    desenhar_poligono(vx_temp, vy_temp, 5, 223);

    vx_temp[0] = 30; vy_temp[0] = 94; vx_temp[1] = 33; vy_temp[1] = 69;
    vx_temp[2] = 40; vy_temp[2] = 45; vx_temp[3] = 35; vy_temp[3] = 69;
    vx_temp[4] = 33; vy_temp[4] = 94;
    desenhar_poligono(vx_temp, vy_temp, 5, 205);

    vx_temp[0] = 33; vy_temp[0] = 93; vx_temp[1] = 34; vy_temp[1] = 69;
    vx_temp[2] = 37; vy_temp[2] = 92;
    desenhar_poligono(vx_temp, vy_temp, 3, 230);

    vx_temp[0] = 39; vy_temp[0] = 94; vx_temp[1] = 44; vy_temp[1] = 78;
    vx_temp[2] = 41; vy_temp[2] = 62; vx_temp[3] = 47; vy_temp[3] = 78;
    vx_temp[4] = 43; vy_temp[4] = 94;
    desenhar_poligono(vx_temp, vy_temp, 5, 246);

    vx_temp[0] = 40; vy_temp[0] = 71; vx_temp[1] = 46; vy_temp[1] = 71;
    vx_temp[2] = 46; vy_temp[2] = 56; vx_temp[3] = 39; vy_temp[3] = 60;
    desenhar_poligono(vx_temp, vy_temp, 4, 203);

    vx_temp[0] = 39; vy_temp[0] = 58; vx_temp[1] = 36; vy_temp[1] = 72;
    vx_temp[2] = 42; vy_temp[2] = 71;
    desenhar_poligono(vx_temp, vy_temp, 3, 200);

    vx_temp[0] = 0; vy_temp[0] = 176; vx_temp[1] = 6; vy_temp[1] = 199;
    vx_temp[2] = 0; vy_temp[2] = 198;
    desenhar_poligono(vx_temp, vy_temp, 3, 206);

    vx_temp[0] = -1; vy_temp[0] = 175; vx_temp[1] = -1; vy_temp[1] = 163;
    vx_temp[2] = 6; vy_temp[2] = 198;
    desenhar_poligono(vx_temp, vy_temp, 3, 205);

    vx_temp[0] = -1; vy_temp[0] = 166; vx_temp[1] = 5; vy_temp[1] = 157;
    vx_temp[2] = 6; vy_temp[2] = 198;
    desenhar_poligono(vx_temp, vy_temp, 3, 204);

    vx_temp[0] = 5; vy_temp[0] = 180; vx_temp[1] = 14; vy_temp[1] = 199;
    vx_temp[2] = 6; vy_temp[2] = 199;
    desenhar_poligono(vx_temp, vy_temp, 3, 206);

    vx_temp[0] = 5; vy_temp[0] = 180; vx_temp[1] = 13; vy_temp[1] = 183;
    vx_temp[2] = 13; vy_temp[2] = 198;
    desenhar_poligono(vx_temp, vy_temp, 3, 205);

    vx_temp[0] = 5; vy_temp[0] = 180; vx_temp[1] = 13; vy_temp[1] = 159;
    vx_temp[2] = 13; vy_temp[2] = 182;
    desenhar_poligono(vx_temp, vy_temp, 3, 231);

    vx_temp[0] = 11; vy_temp[0] = 182; vx_temp[1] = 23; vy_temp[1] = 181;
    vx_temp[2] = 20; vy_temp[2] = 199; vx_temp[3] = 12; vy_temp[3] = 198;
    desenhar_poligono(vx_temp, vy_temp, 4, 222);

    vx_temp[0] = 13; vy_temp[0] = 181; vx_temp[1] = 19; vy_temp[1] = 164;
    vx_temp[2] = 21; vy_temp[2] = 180;
    desenhar_poligono(vx_temp, vy_temp, 3, 230);

    vx_temp[0] = 22; vy_temp[0] = 182; vx_temp[1] = 31; vy_temp[1] = 190;
    vx_temp[2] = 28; vy_temp[2] = 199; vx_temp[3] = 20; vy_temp[3] = 199;
    desenhar_poligono(vx_temp, vy_temp, 4, 232);

    vx_temp[0] = 23; vy_temp[0] = 182; vx_temp[1] = 33; vy_temp[1] = 176;
    vx_temp[2] = 31; vy_temp[2] = 188;
    desenhar_poligono(vx_temp, vy_temp, 3, 230);

    vx_temp[0] = 310; vy_temp[0] = 198; vx_temp[1] = 292; vy_temp[1] = 185;
    vx_temp[2] = 297; vy_temp[2] = 199;
    desenhar_poligono(vx_temp, vy_temp, 3, 206);

    vx_temp[0] = 291; vy_temp[0] = 185; vx_temp[1] = 318; vy_temp[1] = 199;
    vx_temp[2] = 309; vy_temp[2] = 198;
    desenhar_poligono(vx_temp, vy_temp, 3, 205);

    vx_temp[0] = 319; vy_temp[0] = 198; vx_temp[1] = 303; vy_temp[1] = 190;
    vx_temp[2] = 289; vy_temp[2] = 171; vx_temp[3] = 319; vy_temp[3] = 190;
    desenhar_poligono(vx_temp, vy_temp, 4, 223);

    vx_temp[0] = 288; vy_temp[0] = 170; vx_temp[1] = 319; vy_temp[1] = 180;
    vx_temp[2] = 319; vy_temp[2] = 188;
    desenhar_poligono(vx_temp, vy_temp, 3, 204);

    vx_temp[0] = 301; vy_temp[0] = 173; vx_temp[1] = 300; vy_temp[1] = 165;
    vx_temp[2] = 319; vy_temp[2] = 179;
    desenhar_poligono(vx_temp, vy_temp, 3, 223);

    vx_temp[0] = 300; vy_temp[0] = 165; vx_temp[1] = 318; vy_temp[1] = 168;
    vx_temp[2] = 319; vy_temp[2] = 176;
    desenhar_poligono(vx_temp, vy_temp, 3, 207);

    vx_temp[0] = 6; vy_temp[0] = 98; vx_temp[1] = 4; vy_temp[1] = 106;
    vx_temp[2] = 10; vy_temp[2] = 106; vx_temp[3] = 10; vy_temp[3] = 97;
    desenhar_poligono(vx_temp, vy_temp, 4, 241);

    vx_temp[0] = 14; vy_temp[0] = 96; vx_temp[1] = 12; vy_temp[1] = 111;
    vx_temp[2] = 5; vy_temp[2] = 121; vx_temp[3] = 10; vy_temp[3] = 122;
    vx_temp[4] = 15; vy_temp[4] = 112; vx_temp[5] = 17; vy_temp[5] = 97;
    desenhar_poligono(vx_temp, vy_temp, 6, 241);

    vx_temp[0] = 21; vy_temp[0] = 96; vx_temp[1] = 22; vy_temp[1] = 109;
    vx_temp[2] = 28; vy_temp[2] = 107; vx_temp[3] = 29; vy_temp[3] = 95;
    desenhar_poligono(vx_temp, vy_temp, 4, 241);

    vx_temp[0] = 32; vy_temp[0] = 94; vx_temp[1] = 31; vy_temp[1] = 107;
    vx_temp[2] = 29; vy_temp[2] = 126; vx_temp[3] = 35; vy_temp[3] = 105;
    vx_temp[4] = 43; vy_temp[4] = 106; vx_temp[5] = 42; vy_temp[5] = 92;
    desenhar_poligono(vx_temp, vy_temp, 6, 241);

    vx_temp[0] = 99; vy_temp[0] = 89; vx_temp[1] = 99; vy_temp[1] = 83;
    vx_temp[2] = 111; vy_temp[2] = 82; vx_temp[3] = 108; vy_temp[3] = 90;
    desenhar_poligono(vx_temp, vy_temp, 4, 235);

    vx_temp[0] = 99; vy_temp[0] = 89; vx_temp[1] = 101; vy_temp[1] = 94;
    vx_temp[2] = 111; vy_temp[2] = 94; vx_temp[3] = 109; vy_temp[3] = 88;
    desenhar_poligono(vx_temp, vy_temp, 4, 236);

    vx_temp[0] = 111; vy_temp[0] = 82; vx_temp[1] = 115; vy_temp[1] = 87;
    vx_temp[2] = 111; vy_temp[2] = 93; vx_temp[3] = 108; vy_temp[3] = 88;
    desenhar_poligono(vx_temp, vy_temp, 4, 237);

    vx_temp[0] = 99; vy_temp[0] = 94; vx_temp[1] = 101; vy_temp[1] = 88;
    vx_temp[2] = 111; vy_temp[2] = 97; vx_temp[3] = 109; vy_temp[3] = 91;
    desenhar_poligono(vx_temp, vy_temp, 4, 241);

    desenhar_mini_vitoria_regia(55, 145);
}

void desenhar_cena()
{
    int i;
    int rx, ry;
    
    desenhar_fundo_cenario();
    desenhar_mini_vitoria_regia(250, 100);
    desenhar_mini_vitoria_regia(270, 120);

    float fat_y = folha_inclinacao * 0.06;
    int cx = 160, cy = 142;
    
    /* RESPINGO NA ÁGUA */
    int r_esq = cx - 95, r_dir = cx + 95;
    int r_y = cy + (int)(folha_velocidade * 3.0) + 5; 
    desenhar_linha(r_esq, r_y + 12, r_dir, r_y + 12, 244);
    desenhar_linha(r_esq + 10, r_y + 14, r_dir - 10, r_y + 14, 244);

    /* --- VITÓRIA-RÉGIA (CHAMADA GENÉRICA) --- */
    int f_ext_x[8] = {  0,   65,   90,   65,    0,  -65,  -90,  -65 };
    int f_ext_z[8] = { -22, -20,    0,   20,   22,   20,    0,  -20 }; 
    unsigned char cores_fatias[8] = { 220, 221, 222, 221, 220, 221, 222, 221 };
    
    desenhar_vitoria_regia(cx, cy, f_ext_x, f_ext_z, cores_fatias, fat_y, 6);

    /* --- SAPO PRINCIPAL (CHAMADA GENÉRICA) --- */
    int sx = (int)sapo_x + 10; 
    int sy = (int)sapo_y + (int)((sapo_x - 160) * fat_y * 0.5) - 4;
    
    desenhar_sapo(sx, sy, 0.90, sapo_direcao, 230, 231, 232, 233);

    /* Língua */
    if (lingua_ativa)
    {
        for (i = -2; i <= 2; i++)
        {
            /* Recria a lógica do VX usando o offset para a lingua */
            int base_x = sx + (int)(14 * 0.90 * sapo_direcao);
            int base_y = sy + (int)(-8 * 0.90);
            desenhar_linha(base_x, base_y + i, lingua_alvo_x, lingua_alvo_y + i, 249);
        }
    }

    /* Tronco (CHAMADA GENÉRICA) */
    if (tronco_atual.ativo)
    {
        desenhar_tronco((int)tronco_atual.x, (int)tronco_atual.y);
    }

    /* Mosca (Agora com proteção de borda vertical corrigida) */
    if (mosca_atual.ativo)
    {
        int mx = (int)mosca_atual.x, my = (int)mosca_atual.y;
        if (mx > 5 && mx < 315 && my > 1 && my < 199)
        {
            buffer_tela[my * 320 + mx] = 0; 
            buffer_tela[my * 320 + mx - 1] = 1; 
            buffer_tela[my * 320 + mx + 1] = 1; 
            buffer_tela[(my - 1) * 320 + mx - 2] = 1; 
            buffer_tela[(my - 1) * 320 + mx + 2] = 1; 
        }
    }

    /* HUD */
    for (ry = 188; ry < 200; ry++)
    {
        for (rx = 0; rx < 320; rx++)
            buffer_tela[ry * 320 + rx] = 0;
    }

    unsigned char cor_ui = 252; 

    desenhar_linha(10, 191, 10, 196, cor_ui);
    desenhar_linha(10, 196, 13, 196, cor_ui);
    desenhar_linha(16, 191, 16, 196, cor_ui);
    desenhar_linha(19, 191, 19, 196, cor_ui);
    desenhar_linha(19, 191, 22, 191, cor_ui);
    desenhar_linha(19, 193, 21, 193, cor_ui);
    desenhar_linha(25, 191, 25, 196, cor_ui);
    desenhar_linha(25, 191, 28, 191, cor_ui);
    desenhar_linha(25, 193, 27, 193, cor_ui);
    desenhar_linha(25, 196, 28, 196, cor_ui);

    for (i = 0; i < 5; i++)
    {
        int hx = 38 + (i * 10);
        int hy = 191;
        unsigned char cor_coracao = (i < vida) ? 252 : 2; 

        if (i < vida)
        {
            buffer_tela[(hy + 1) * 320 + hx + 0] = cor_coracao;
            buffer_tela[(hy + 1) * 320 + hx + 2] = cor_coracao;
            buffer_tela[(hy + 2) * 320 + hx + 0] = cor_coracao;
            buffer_tela[(hy + 2) * 320 + hx + 1] = cor_coracao;
            buffer_tela[(hy + 2) * 320 + hx + 2] = cor_coracao;
            buffer_tela[(hy + 3) * 320 + hx + 1] = cor_coracao;
        }
        else
        {
            buffer_tela[(hy + 2) * 320 + hx + 1] = cor_coracao;
        }
    }

    int cx_placar = 145;
    int centena = (pontuacao / 100) % 10;
    int dezena = (pontuacao / 10) % 10;
    int unidade = pontuacao % 10;
    
    desenhar_caractere(cx_placar, 191, 0, cor_ui);
    desenhar_caractere(cx_placar + 6, 191, 0, cor_ui);
    desenhar_caractere(cx_placar + 12, 191, centena, cor_ui);
    desenhar_caractere(cx_placar + 18, 191, dezena, cor_ui);
    desenhar_caractere(cx_placar + 24, 191, unidade, cor_ui);

    if (lingua_cooldown == 0)
    {
        desenhar_linha(270, 191, 273, 194, cor_ui);
        desenhar_linha(273, 194, 271, 194, cor_ui);
        desenhar_linha(271, 194, 274, 197, cor_ui);
    }
}

void desenhar_moldura_chanfrada(int x1, int y1, int x2, int y2, unsigned char cor_borda, unsigned char cor_fundo)
{
    int rx, ry;
    
    for (ry = y1 + 1; ry < y2; ry++)
    {
        for (rx = x1 + 1; rx < x2; rx++)
        {
            if (cor_fundo < 255)
                buffer_tela[ry * 320 + rx] = cor_fundo;
        }
    }

    int tamanho_chanfro = 4;

    desenhar_linha(x1 + tamanho_chanfro, y1, x2 - tamanho_chanfro, y1, cor_borda); 
    desenhar_linha(x1 + tamanho_chanfro, y2, x2 - tamanho_chanfro, y2, cor_borda); 
    desenhar_linha(x1, y1 + tamanho_chanfro, x1, y2 - tamanho_chanfro, cor_borda); 
    desenhar_linha(x2, y1 + tamanho_chanfro, x2, y2 - tamanho_chanfro, cor_borda); 

    desenhar_linha(x1, y1 + tamanho_chanfro, x1 + tamanho_chanfro, y1, cor_borda); 
    desenhar_linha(x2 - tamanho_chanfro, y1, x2, y1 + tamanho_chanfro, cor_borda); 
    desenhar_linha(x1, y2 - tamanho_chanfro, x1 + tamanho_chanfro, y2, cor_borda); 
    desenhar_linha(x2 - tamanho_chanfro, y2, x2, y2 - tamanho_chanfro, cor_borda); 
}

void desenhar_menu()
{
    int i;
    desenhar_fundo_cenario();

    /* --- FLOR DE LÓTUS --- */
    desenhar_lotus(160, 20);

    /* --- TÍTULO DO JOGO --- */
    desenhar_moldura_chanfrada(60, 18, 260, 38, 252, 243);
    desenhar_texto_5x7(104, 25, "LILLY & FLIP", 252);

    /* --- SCOREBOARD --- */
    desenhar_moldura_chanfrada(205, 45, 315, 178, 252, 240);
    desenhar_texto_5x7(242, 52, "TOP 5", 252);

    for (i = 0; i < 5; i++)
    {
        int y_pos = 68 + (i * 22);
        char pos_str[2];
        pos_str[0] = '1' + i;
        pos_str[1] = '\0';
        desenhar_texto_5x7(218, y_pos, pos_str, 252);
        desenhar_texto_5x7(238, y_pos, ranking[i].nome, 245);

        char pont_str[10];
        sprintf(pont_str, "%03d", ranking[i].pontuacao);
        desenhar_texto_5x7(275, y_pos, pont_str, 245);
    }

    /* --- TRONCO BOIANDO (CHAMADA GENÉRICA) --- */
    desenhar_tronco(250, 180);

    /* --- SELETOR DE COR --- */
    int seletor_cx = 40, seletor_cy = 80;
    desenhar_linha(seletor_cx+10, seletor_cy+8, seletor_cx+15,  seletor_cy+3, 252); 
    desenhar_linha(seletor_cx+15, seletor_cy+3, seletor_cx+20,  seletor_cy+8, 252);
    desenhar_linha(seletor_cx+10, seletor_cy+32, seletor_cx+15, seletor_cy+37, 252); 
    desenhar_linha(seletor_cx+15, seletor_cy+37, seletor_cx+20, seletor_cy+32, 252);

    if (cor_sapo_escolhida == 0)
        desenhar_texto_5x7(seletor_cx+6, seletor_cy+16, "FLIP", 230);
    else
        desenhar_texto_5x7(seletor_cx+3, seletor_cy+16, "Lilly", 225);

    /* --- VITÓRIA-RÉGIA REDUZIDA (CHAMADA GENÉRICA) --- */
    int f_cx = 130, f_cy = 118;
    int f_ext_x[8] = {  0,   45,   65,   45,    0,  -45,  -65,  -45 };
    int f_ext_z[8] = { -16, -14,    0,   14,   16,   14,    0,  -14 };
    unsigned char cores_fatias[8] = { 220, 221, 222, 221, 220, 221, 222, 221 };
    
    desenhar_vitoria_regia(f_cx, f_cy, f_ext_x, f_ext_z, cores_fatias, 0.0, 5);

    /* --- SAPO DE PREVIEW (CHAMADA GENÉRICA) --- */
    int sx = 130;
    int sy = 105;
    int c_topo = (cor_sapo_escolhida == 0) ? 230 : 225;
    int c_lado = (cor_sapo_escolhida == 0) ? 231 : 226;
    int c_sombra = (cor_sapo_escolhida == 0) ? 232 : 227;
    int c_papo = (cor_sapo_escolhida == 0) ? 233 : 228;

    desenhar_sapo(sx, sy, 0.75, 1, c_topo, c_lado, c_sombra, c_papo);

    /* --- BOTÃO START --- */
    desenhar_moldura_chanfrada(45, 153, 175, 178, 252, 245);
    desenhar_texto_5x7(96, 160, "START", 0);
    desenhar_texto(77, 170, "press space", 0);
}

int main()
{
    int tecla = 0;
    abrir_graficos();

    while (tecla != 27)
    {
        if (kbhit())
        {
            tecla = getch();
            if (tecla == 0 || tecla == 0xE0)
                tecla = getch();

            if (estado_jogo == 0)
            {
                if (tecla == 72 || tecla == 80)
                {
                    cor_sapo_escolhida = !cor_sapo_escolhida;
                }
                else if (tecla == 13 || tecla == 32)
                {
                    estado_jogo = 1;
                    pontuacao = 0;
                    vida = 5;
                    sapo_vivo = 1;
                    folha_inclinacao = 5.0;
                    folha_velocidade = 0.0;
                    sapo_x = 160.0;
                    sapo_y = 127.0;
                    sapo_no_chao = 1;
                }
            }
            else if (estado_jogo == 1)
            {
                if (sapo_no_chao)
                {
                    float imp_h = (sapo_atordoado_timer > 0) ? 1.4 : 2.8;
                    float imp_v = (sapo_atordoado_timer > 0) ? -2.5 : -4.5; 
                    if (tecla == 75)
                    {
                        sapo_vel_x = -imp_h;
                        sapo_vel_y = imp_v;
                        sapo_no_chao = 0;
                        folha_velocidade -= 0.3;
                        sapo_direcao = -1;
                    }
                    if (tecla == 77)
                    {
                        sapo_vel_x = imp_h;
                        sapo_vel_y = imp_v;
                        sapo_no_chao = 0;
                        folha_velocidade += 0.3;
                        sapo_direcao = 1;
                    }
                }
                if (tecla == 32 && !lingua_ativa && lingua_cooldown == 0)
                {
                    int alvo_x_temp, alvo_y_temp;
                    int atirando_na_mosca = 0;

                    if (mosca_atual.ativo && abs(sapo_x - mosca_atual.x) < abs(sapo_x - tronco_atual.x))
                    {
                        alvo_x_temp = (int)mosca_atual.x;
                        alvo_y_temp = (int)mosca_atual.y;
                        atirando_na_mosca = 1;
                    }
                    else
                    {
                        alvo_x_temp = (int)tronco_atual.x;
                        alvo_y_temp = (int)tronco_atual.y;
                    }

                    int direcao_alvo = alvo_x_temp - (int)sapo_x;
                    if ((sapo_direcao == 1 && direcao_alvo < -50) || (sapo_direcao == -1 && direcao_alvo > 50))
                    {
                        lingua_cooldown = 5; 
                    }
                    else
                    {
                        lingua_ativa = 1;
                        lingua_timer = 6;
                        lingua_alvo_x = alvo_x_temp;
                        lingua_alvo_y = alvo_y_temp;

                        if (atirando_na_mosca)
                        {
                            if (abs(lingua_alvo_x - mosca_atual.x) <= 12)
                            {
                                pontuacao += 10;
                                folha_velocidade *= 0.40;
                                lingua_cooldown = 0;
                                vida++;
                                if (vida > 5) vida = 5;
                                mosca_atual.x = 40 + (rand() % 240);
                                mosca_atual.y = 30 + (rand() % 30);
                            }
                            else
                            {
                                lingua_cooldown = 40;
                            }
                        }
                        else
                        {
                            if (tronco_atual.y > 0 && tronco_atual.y < 140)
                            {
                                pontuacao += 2;
                                tronco_atual.x = 80 + (rand() % 160);
                                tronco_atual.y = 0;
                                lingua_cooldown = 30;
                            }
                            else
                            {
                                lingua_cooldown = 40;
                            }
                        }
                    }
                }
            }
        }

        if (estado_jogo == 0)
        {
            desenhar_menu();
        }
        else
        {
            atualizar_jogo();
            desenhar_cena();
            
            if (!sapo_vivo)
            {
                estado_jogo = 0;
            }
        }

        if (tela_vga != NULL)
            memcpy(tela_vga, buffer_tela, 64000);
        
        delay(16);
    }

    fechar_graficos();
    printf("\n=================================================");
    printf("\n Jogo encerrado. Obrigado por jogar! ");
    printf("\n=================================================\n");
    return 0;
}