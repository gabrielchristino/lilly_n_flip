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
static unsigned char fontes_numeros[10][5] = {
    {0x07, 0x05, 0x05, 0x05, 0x07}, /* 0 */
    {0x02, 0x02, 0x02, 0x02, 0x02}, /* 1 */
    {0x07, 0x01, 0x07, 0x04, 0x07}, /* 2 */
    {0x07, 0x01, 0x07, 0x01, 0x07}, /* 3 */
    {0x05, 0x05, 0x07, 0x01, 0x01}, /* 4 */
    {0x07, 0x04, 0x07, 0x01, 0x07}, /* 5 */
    {0x07, 0x04, 0x07, 0x05, 0x07}, /* 6 */
    {0x07, 0x01, 0x01, 0x01, 0x01}, /* 7 */
    {0x07, 0x05, 0x07, 0x05, 0x07}, /* 8 */
    {0x07, 0x05, 0x07, 0x01, 0x07}  /* 9 */
};

void definir_cor_vga(int indice, int r, int g, int b)
{
    outportb(0x03C8, indice);
    outportb(0x03C9, r);
    outportb(0x03C9, g);
    outportb(0x03C9, b);
}

void configurar_paleta_customizada()
{
    definir_cor_vga(1, 5, 8, 30);
    definir_cor_vga(2, 6, 20, 6);    /* Verde Sombra (Dorso) */
    definir_cor_vga(10, 15, 42, 12); /* Verde Medio (Vitoria-Regia) */
    definir_cor_vga(3, 45, 55, 15);  /* Verde Claro Amarelado (Papo) */
    definir_cor_vga(4, 45, 10, 15);
    definir_cor_vga(6, 24, 12, 6);   /* Marrom Sombreado */
    definir_cor_vga(14, 34, 18, 8);  /* Marrom Medio */
    definir_cor_vga(5, 44, 24, 12);  /* Marrom Claro */
    definir_cor_vga(11, 12, 22, 50);
    definir_cor_vga(13, 60, 15, 40); /* Língua / Rosa */

    /* --- TONS DO GRADIENTE DO CÉU E HORIZONTE --- */
    definir_cor_vga(8,  6, 10, 24);   /* Azul um pouco mais claro no topo */
    definir_cor_vga(9,  6, 12, 28);   /* Azul escuro intermediário */
    definir_cor_vga(12, 12, 22, 45); /* Azul claro da transição */
    definir_cor_vga(15, 45, 18, 35); /* Tom avermelhado/rosa do horizonte */
    
    /* --- BRANCO LIVRE NO ÍNDICE 16 --- */
    definir_cor_vga(16, 63, 63, 63); /* Branco puro para os olhos */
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
    configurar_paleta_customizada();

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
        if (vy[i] < min_y)
            min_y = vy[i];
        if (vy[i] > max_y)
            max_y = vy[i];
    }
    if (min_y < 0)
        min_y = 0;
    if (max_y >= 200)
        max_y = 199;
    if (min_y > max_y)
        return;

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
        if (y1 == y2)
            continue;
        if (y1 > y2)
        {
            int tx = x1;
            x1 = x2;
            x2 = tx;
            int ty = y1;
            y1 = y2;
            y2 = ty;
        }
        for (y = y1; y <= y2; y++)
        {
            if (y >= 0 && y < 200)
            {
                int x = x1 + (x2 - x1) * (y - y1) / (y2 - y1);
                if (x < left_x[y])
                    left_x[y] = x;
                if (x > right_x[y])
                    right_x[y] = x;
            }
        }
    }

    for (y = min_y; y <= max_y; y++)
    {
        int xs = left_x[y], xe = right_x[y];
        if (xs < 0)
            xs = 0;
        if (xe >= 320)
            xe = 319;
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

void desenhar_digito(int x, int y, int num, unsigned char cor)
{
    int row, col;
    if (num < 0 || num > 9)
        return;
    for (row = 0; row < 5; row++)
    {
        unsigned char bits = fontes_numeros[num][row];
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

void atualizar_jogo()
{
    if (sapo_no_chao)
        folha_velocidade += (sapo_x - 160.0) * 0.0015;
    folha_inclinacao += folha_velocidade;
    folha_velocidade *= 0.85;

    if (folha_inclinacao > 25.0)
        folha_inclinacao = 25.0;
    if (folha_inclinacao < -25.0)
        folha_inclinacao = -25.0;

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
            folha_velocidade += (sapo_x - 160.0) * 0.03;
        }
    }
    else
    {
        sapo_y = altura_folha_sapo;
        sapo_x += folha_inclinacao * 0.04;
    }

    if (sapo_atordoado_timer > 0)
        sapo_atordoado_timer--;
    if (lingua_ativa)
    {
        lingua_timer--;
        if (lingua_timer <= 0)
            lingua_ativa = 0;
    }
    if (lingua_cooldown > 0)
        lingua_cooldown--;

    int limite_esq = 160 - (int)(comprimento_folha / 2) + 15;
    int limite_dir = 160 + (int)(comprimento_folha / 2) - 15;
    if (sapo_x < limite_esq)
        sapo_x = limite_esq;
    if (sapo_x > limite_dir)
        sapo_x = limite_dir;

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
                if (vida <= 0)
                    sapo_vivo = 0;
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
    if (folha_inclinacao >= 24.5 || folha_inclinacao <= -24.5)
        sapo_vivo = 0;
}

void desenhar_cena()
{
    int y, i;
    int px[6], py[6], bx[6], by[6];
    int ex[6], ey[6], dx[6], dy[6];
    int rx, ry;
    int temp_x, temp_y;

    /* 1. GRADIENTE SUAVE LINHA A LINHA */
    for (y = 0; y < 98; y++)
    {
        unsigned char cor_ceu;

        if (y < 40)
        {
            cor_ceu = 8;
        }
        else if (y < 65)
        {
            cor_ceu = 9;
        }
        else if (y < 85)
        {
            cor_ceu = 12;
        }
        else if (y < 92)
        {
            cor_ceu = (y % 2 == 0) ? 12 : 15;
        }
        else if (y < 100)
        {
            cor_ceu = 15;
        }
        else
        {
            cor_ceu = 1;
        }

        memset(&buffer_tela[y * 320], cor_ceu, 320);
    }

    for (y = 98; y < 185; y++)
        memset(&buffer_tela[y * 320], 1, 320);
    for (y = 185; y < 200; y++)
        memset(&buffer_tela[y * 320], 0, 320);

    float fat_y = folha_inclinacao * 0.06;
    int cx = 160, cy = 142;
    int h_larg = (int)(comprimento_folha / 2);

    /* 2. REFLEXO */
    int r_esq = cx - h_larg - 8, r_dir = cx + h_larg + 8;
    int r_y = cy + (int)(folha_velocidade * 3.0);
    desenhar_linha(r_esq, r_y + 10, r_dir, r_y + 10, 11);

    /* 3. VITÓRIA-RÉGIA */
    temp_x = cx - h_larg;
    temp_y = cy + (int)((temp_x - cx) * fat_y);
    px[0] = temp_x;
    py[0] = temp_y;

    temp_x = cx - h_larg / 2;
    temp_y = cy + (int)((temp_x - cx) * fat_y) - 10;
    px[1] = temp_x;
    py[1] = temp_y;

    temp_x = cx + h_larg / 2;
    temp_y = cy + (int)((temp_x - cx) * fat_y) - 10;
    px[2] = temp_x;
    py[2] = temp_y;

    temp_x = cx + h_larg;
    temp_y = cy + (int)((temp_x - cx) * fat_y);
    px[3] = temp_x;
    py[3] = temp_y;

    temp_x = cx + h_larg / 2;
    temp_y = cy + (int)((temp_x - cx) * fat_y) + 10;
    px[4] = temp_x;
    py[4] = temp_y;

    temp_x = cx - h_larg / 2;
    temp_y = cy + (int)((temp_x - cx) * fat_y) + 10;
    px[5] = temp_x;
    py[5] = temp_y;

    for (i = 0; i < 6; i++)
    {
        bx[i] = px[i];
        by[i] = py[i] + 7;
    }
    for (i = 0; i < 5; i++)
    {
        vx_temp[0] = px[i];
        vx_temp[1] = px[i + 1];
        vx_temp[2] = bx[i + 1];
        vx_temp[3] = bx[i];
        vy_temp[0] = py[i];
        vy_temp[1] = py[i + 1];
        vy_temp[2] = by[i + 1];
        vy_temp[3] = by[i];
        desenhar_poligono(vx_temp, vy_temp, 4, 2);
    }
    vx_temp[0] = px[0];
    vx_temp[1] = px[5];
    vx_temp[2] = bx[5];
    vx_temp[3] = bx[0];
    vy_temp[0] = py[0];
    vy_temp[1] = py[5];
    vy_temp[2] = by[5];
    vy_temp[3] = by[0];
    desenhar_poligono(vx_temp, vy_temp, 4, 2);
    desenhar_poligono(px, py, 6, 10);

/* --- SAPO LOW-POLY GEOMÉTRICO (ESTILO REFERÊNCIA) --- */
    int sx = (int)sapo_x, sy = (int)sapo_y;
    unsigned char c_dorso = (sapo_atordoado_timer > 0) ? 14 : 2;
    unsigned char c_papo  = (sapo_atordoado_timer > 0) ? 14 : 3;
    unsigned char c_luz   = (sapo_atordoado_timer > 0) ? 5  : 10;

    /* 1. CORPO INFERIOR (Concha/Diamante base - Papo/Barriga) */
    vx_temp[0] = sx - 6;  vy_temp[0] = sy - 4;
    vx_temp[1] = sx + 4;  vy_temp[1] = sy - 10;
    vx_temp[2] = sx + 14; vy_temp[2] = sy - 4;
    vx_temp[3] = sx + 4;  vy_temp[3] = sy + 2;
    desenhar_poligono(vx_temp, vy_temp, 4, c_papo);

    /* 2. CORPO SUPERIOR (Concha/Diamante superior espelhada - Costas/Dorso) */
    vx_temp[0] = sx - 10; vy_temp[0] = sy - 8;
    vx_temp[1] = sx + 0;  vy_temp[1] = sy - 16;
    vx_temp[2] = sx + 10; vy_temp[2] = sy - 10;
    vx_temp[3] = sx + 0;  vy_temp[3] = sy - 2;
    desenhar_poligono(vx_temp, vy_temp, 4, c_dorso);

    /* 3. BOCA ABERTA NA QUINA (Triângulo vermelho na quina frontal) */
    vx_temp[0] = sx + 10; vy_temp[0] = sy - 10;
    vx_temp[1] = sx + 16; vy_temp[1] = sy - 8;
    vx_temp[2] = sx + 12; vy_temp[2] = sy - 4;
    desenhar_poligono(vx_temp, vy_temp, 3, 4);

    /* 4. PERNA TRASEIRA EM 'V' DEITADO */
    vx_temp[0] = sx - 18; vy_temp[0] = sy - 12;
    vx_temp[1] = sx - 8;  vy_temp[1] = sy - 16;
    vx_temp[2] = sx - 12; vy_temp[2] = sy - 6;
    desenhar_poligono(vx_temp, vy_temp, 3, c_dorso);

    /* 5. PERNA DIANTEIRA (Apoio na folha) */
    vx_temp[0] = sx + 2;  vy_temp[0] = sy - 6;
    vx_temp[1] = sx + 8;  vy_temp[1] = sy - 4;
    vx_temp[2] = sx + 10; vy_temp[2] = sy + 2;
    vx_temp[3] = sx + 4;  vy_temp[3] = sy + 2;
    desenhar_poligono(vx_temp, vy_temp, 4, c_luz);

    /* 6. OLHOS NA PARTE SUPERIOR */
    /* Olho esquerdo */
    vx_temp[0] = sx + 2;  vy_temp[0] = sy - 20;
    vx_temp[1] = sx + 6;  vy_temp[1] = sy - 20;
    vx_temp[2] = sx + 6;  vy_temp[2] = sy - 14;
    vx_temp[3] = sx + 2;  vy_temp[3] = sy - 14;
    desenhar_poligono(vx_temp, vy_temp, 4, 16);
    if (sy - 17 >= 0 && sy - 17 < 200)
        buffer_tela[(sy - 17) * 320 + (sx + 4)] = 0;

    /* Olho direito */
    vx_temp[0] = sx + 7;  vy_temp[0] = sy - 22;
    vx_temp[1] = sx + 11; vy_temp[1] = sy - 22;
    vx_temp[2] = sx + 11; vy_temp[2] = sy - 16;
    vx_temp[3] = sx + 7;  vy_temp[3] = sy - 16;
    desenhar_poligono(vx_temp, vy_temp, 4, 16);
    if (sy - 19 >= 0 && sy - 19 < 200)
        buffer_tela[(sy - 19) * 320 + (sx + 9)] = 0;

    /* 7. LÍNGUA ROSA (Se ativada) */
    if (lingua_ativa)
    {
        for (i = -1; i <= 1; i++)
        {
            desenhar_linha(sx + 14, sy - 8 + i, lingua_alvo_x, lingua_alvo_y + i, 13);
        }
    }

    /* 6. TRONCO HEXAGONAL */
    if (tronco_atual.ativo)
    {
        int tx = (int)tronco_atual.x, ty = (int)tronco_atual.y;
        int comp = 45;

        dx[0] = tx;
        dy[0] = ty - 12;
        dx[1] = tx - 6;
        dy[1] = ty - 6;
        dx[2] = tx - 6;
        dy[2] = ty + 2;
        dx[3] = tx;
        dy[3] = ty + 8;
        dx[4] = tx + 8;
        dy[4] = ty + 2;
        dx[5] = tx + 8;
        dy[5] = ty - 6;

        for (i = 0; i < 6; i++)
        {
            ex[i] = dx[i] - comp;
            ey[i] = dy[i];
        }
        desenhar_poligono(ex, ey, 6, 6);

        vx_temp[0] = ex[0];
        vx_temp[1] = dx[0];
        vx_temp[2] = dx[1];
        vx_temp[3] = ex[1];
        vy_temp[0] = ey[0];
        vy_temp[1] = dy[0];
        vy_temp[2] = dy[1];
        vy_temp[3] = ey[1];
        desenhar_poligono(vx_temp, vy_temp, 4, 5);

        vx_temp[0] = ex[1];
        vx_temp[1] = dx[1];
        vx_temp[2] = dx[2];
        vx_temp[3] = ex[2];
        vy_temp[0] = ey[1];
        vy_temp[1] = dy[1];
        vy_temp[2] = dy[2];
        vy_temp[3] = ey[2];
        desenhar_poligono(vx_temp, vy_temp, 4, 14);

        vx_temp[0] = ex[2];
        vx_temp[1] = dx[2];
        vx_temp[2] = dx[3];
        vx_temp[3] = ex[3];
        vy_temp[0] = ey[2];
        vy_temp[1] = dy[2];
        vy_temp[2] = dy[3];
        vy_temp[3] = ey[3];
        desenhar_poligono(vx_temp, vy_temp, 4, 6);

        desenhar_poligono(dx, dy, 6, 14);
    }

    /* 7. MOSCA */
    if (mosca_atual.ativo)
    {
        int mx = (int)mosca_atual.x, my = (int)mosca_atual.y;
        if (mx > 5 && mx < 315)
        {
            buffer_tela[my * 320 + mx] = 0;
            buffer_tela[my * 320 + mx - 1] = 0;
            buffer_tela[my * 320 + mx + 1] = 0;
            buffer_tela[(my - 1) * 320 + mx - 2] = 0;
            buffer_tela[(my - 1) * 320 + mx + 2] = 0;
        }
    }

    /* 8. HUD INFERIOR COM TEXTO "LIFE" E 5 CORAÇÕES MÁXIMOS */
    for (ry = 188; ry < 200; ry++)
    {
        for (rx = 0; rx < 320; rx++)
            buffer_tela[ry * 320 + rx] = 0;
    }

    desenhar_linha(10, 191, 10, 196, 14);
    desenhar_linha(10, 196, 13, 196, 14);
    
    desenhar_linha(16, 191, 16, 196, 14);
    
    desenhar_linha(19, 191, 19, 196, 14);
    desenhar_linha(19, 191, 22, 191, 14);
    desenhar_linha(19, 193, 21, 193, 14);
    
    desenhar_linha(25, 191, 25, 196, 14);
    desenhar_linha(25, 191, 28, 191, 14);
    desenhar_linha(25, 193, 27, 193, 14);
    desenhar_linha(25, 196, 28, 196, 14);

    for (i = 0; i < 5; i++)
    {
        int hx = 38 + (i * 10);
        int hy = 191;
        
        unsigned char cor_coracao = (i < vida) ? 10 : 8;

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
    
    desenhar_digito(cx_placar, 191, 0, 14);
    desenhar_digito(cx_placar + 6, 191, 0, 14);
    desenhar_digito(cx_placar + 12, 191, centena, 14);
    desenhar_digito(cx_placar + 18, 191, dezena, 14);
    desenhar_digito(cx_placar + 24, 191, unidade, 14);

    if (lingua_cooldown == 0)
    {
        desenhar_linha(270, 191, 273, 194, 10);
        desenhar_linha(273, 194, 271, 194, 10);
        desenhar_linha(271, 194, 274, 197, 10);
    }
}

int main()
{
    int tecla = 0;
    abrir_graficos();
    while (tecla != 27 && sapo_vivo)
    {
        if (kbhit())
        {
            tecla = getch();
            if (tecla == 0 || tecla == 0xE0)
                tecla = getch();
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
                }
                if (tecla == 77)
                {
                    sapo_vel_x = imp_h;
                    sapo_vel_y = imp_v;
                    sapo_no_chao = 0;
                    folha_velocidade += 0.3;
                }
            }
            if (tecla == 32 && !lingua_ativa && lingua_cooldown == 0)
            {
                lingua_ativa = 1;
                lingua_timer = 6;
                if (mosca_atual.ativo && abs(sapo_x - mosca_atual.x) < abs(sapo_x - tronco_atual.x))
                {
                    lingua_alvo_x = (int)mosca_atual.x;
                    lingua_alvo_y = (int)mosca_atual.y;
                    if (abs(lingua_alvo_x - mosca_atual.x) <= 12)
                    {
                        pontuacao += 10;
                        folha_velocidade *= 0.40;
                        lingua_cooldown = 0;
                        vida++;
                        if (vida > 5)
                            vida = 5;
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
                    lingua_alvo_x = (int)tronco_atual.x;
                    lingua_alvo_y = (int)tronco_atual.y;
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
        atualizar_jogo();
        desenhar_cena();
        if (tela_vga != NULL)
            memcpy(tela_vga, buffer_tela, 64000);
        delay(16);
    }
    fechar_graficos();
    printf("\n=================================================");
    printf("\n O sapo escorregou e caiu no lago azul! ");
    printf("\n PONTUACAO OBTIDA: %d pontos", pontuacao);
    printf("\n=================================================\n");
    return 0;
}