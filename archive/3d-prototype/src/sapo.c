#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cstring>
#include <conio.h>
#include <dos.h>
#include <sys/nearptr.h>
#include <time.h>
#include <math.h>

unsigned char *tela_vga = NULL;
static unsigned char buffer_tela[64000];

static int left_x[200];
static int right_x[200];
static int vx_temp[10];
static int vy_temp[10];

void definir_cor_vga(int indice, int r, int g, int b)
{
    outportb(0x03C8, indice);
    outportb(0x03C9, r);
    outportb(0x03C9, g);
    outportb(0x03C9, b);
}

void configurar_paleta()
{
    definir_cor_vga(1, 5, 8, 30);    /* Fundo / Água */
    definir_cor_vga(2, 6, 20, 6);    /* Verde Sombra */
    definir_cor_vga(3, 45, 55, 15);  /* Verde Claro / Papo */
    definir_cor_vga(10, 15, 42, 12); /* Vitória-Régia */
    definir_cor_vga(11, 20, 52, 22); /* Vitória-Régia */
    definir_cor_vga(15, 63, 63, 63); /* Branco*/
}

void abrir_graficos()
{
    if (__djgpp_nearptr_enable() == 0)
    {
        printf("Erro critico: Sem acesso a memoria.\n");
        exit(1);
    }
    tela_vga = (unsigned char *)(__djgpp_conventional_base + 0xA0000);
    __asm__ __volatile__("int $0x10" : : "a"(0x0013));
    configurar_paleta();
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


void desenhar_Cena_Isolada()
{
    int y;
    /* Fundo azul */
    for (y = 0; y < 200; y++)
        memset(&buffer_tela[y * 320], 15, 320);

    /* Vitória-Régia de referência no centro */
    int px[6] = {95, 125, 195, 225, 195, 125};
    int py[6] = {140, 130, 130, 140, 150, 150};
    desenhar_poligono(px, py, 6, 10);

    /* --- BASE DO SAPO (APROVADA) --- */
    int sx = 160; 
    int sy = 138; 

    /* 1. Base Traseira (Triângulo Verde Escuro) */
    vx_temp[0] = sx - 34; vy_temp[0] = sy - 4;
    vx_temp[1] = sx + 5;  vy_temp[1] = sy - 10;
    vx_temp[2] = sx - 15; vy_temp[2] = sy + 6;
    desenhar_poligono(vx_temp, vy_temp, 3, 2);

    /* 7. Perna Dianteira Esquerda */
    vx_temp[0] = sx + 11; vy_temp[0] = sy ;
    vx_temp[1] = sx + 18; vy_temp[1] = sy - 3;
    vx_temp[2] = sx + 30; vy_temp[2] = sy + 7;
    vx_temp[3] = sx + 30; vy_temp[3] = sy + 12;
    desenhar_poligono(vx_temp, vy_temp, 4, 10);

    vx_temp[0] = sx + 11;  vy_temp[0] = sy + 6;
    vx_temp[1] = sx + 11; vy_temp[1] = sy;
    vx_temp[2] = sx + 30; vy_temp[2] = sy + 12;
    desenhar_poligono(vx_temp, vy_temp, 3, 2);

    /* 2. Base Dianteira / Papo (Paralelogramo Verde Claro) */
    vx_temp[0] = sx + 5;  vy_temp[0] = sy - 10;
    vx_temp[1] = sx + 30; vy_temp[1] = sy - 14;
    vx_temp[2] = sx + 15; vy_temp[2] = sy ;
    vx_temp[3] = sx - 15; vy_temp[3] = sy + 6;
    desenhar_poligono(vx_temp, vy_temp, 4, 3);

    vx_temp[0] = sx + 25; vy_temp[0] = sy + 5;
    vx_temp[1] = sx + 25; vy_temp[1] = sy + 10;
    vx_temp[2] = sx + 30; vy_temp[2] = sy + 12;
    vx_temp[3] = sx + 40; vy_temp[3] = sy + 5;
    desenhar_poligono(vx_temp, vy_temp, 4, 10);

    /* 3. Topo Traseiro (Verde Escuro espelhado para cima) */
    vx_temp[0] = sx + 5; vy_temp[0] = sy - 10;
    vx_temp[1] = sx - 34; vy_temp[1] = sy - 4;
    vx_temp[2] = sx - 24; vy_temp[2] = sy - 20;
    vx_temp[3] = sx ; vy_temp[3] = sy - 28;
    desenhar_poligono(vx_temp, vy_temp, 4, 10);

    /* 6. Olho esquerdo */
    vx_temp[0] = sx + 17.5; vy_temp[0] = sy - 37.0; // Topo
    vx_temp[1] = sx + 22.5; vy_temp[1] = sy - 35.5; // Topo-Direita
    vx_temp[2] = sx + 24.5; vy_temp[2] = sy - 30.0; // Direita
    vx_temp[3] = sx + 22.5; vy_temp[3] = sy - 24.5; // Base-Direita (acima do trapézio)
    vx_temp[4] = sx + 17.5; vy_temp[4] = sy - 23.0; // Base
    vx_temp[5] = sx + 12.5; vy_temp[5] = sy - 24.5; // Base-Esquerda (acima do trapézio)
    vx_temp[6] = sx + 10.5; vy_temp[6] = sy - 30.0; // Esquerda
    vx_temp[7] = sx + 12.5; vy_temp[7] = sy - 35.5; // Topo-Esquerda
    desenhar_poligono(vx_temp, vy_temp, 8, 10);

    vx_temp[0] = sx + 19.0; vy_temp[0] = sy - 35.0; // Topo
    vx_temp[1] = sx + 22.5; vy_temp[1] = sy - 34.0; // Topo-Direita
    vx_temp[2] = sx + 24.0; vy_temp[2] = sy - 30.0; // Direita
    vx_temp[3] = sx + 22.5; vy_temp[3] = sy - 26.0; // Base-Direita
    vx_temp[4] = sx + 19.0; vy_temp[4] = sy - 25.0; // Base
    vx_temp[5] = sx + 15.5; vy_temp[5] = sy - 26.0; // Base-Esquerda
    vx_temp[6] = sx + 14.0; vy_temp[6] = sy - 30.0; // Esquerda
    vx_temp[7] = sx + 15.5; vy_temp[7] = sy - 34.0; // Topo-Esquerda
    desenhar_poligono(vx_temp, vy_temp, 8, 15);

    vx_temp[0] = sx + 19.5; vy_temp[0] = sy - 32.5; // Topo
    vx_temp[1] = sx + 21.0; vy_temp[1] = sy - 32.0; // Topo-Direita
    vx_temp[2] = sx + 21.5; vy_temp[2] = sy - 30.0; // Direita
    vx_temp[3] = sx + 21.0; vy_temp[3] = sy - 28.0; // Base-Direita
    vx_temp[4] = sx + 19.5; vy_temp[4] = sy - 27.5; // Base
    vx_temp[5] = sx + 18.0; vy_temp[5] = sy - 28.0; // Base-Esquerda
    vx_temp[6] = sx + 17.5; vy_temp[6] = sy - 30.0; // Esquerda
    vx_temp[7] = sx + 18.0; vy_temp[7] = sy - 32.0; // Topo-Esquerda
    desenhar_poligono(vx_temp, vy_temp, 8, 0);

    /* 4. Topo Dianteiro / Cabeça (Paralelogramo Verde Claro espelhado) */
    vx_temp[0] = sx + 5; vy_temp[0] = sy - 10;
    vx_temp[1] = sx + 30; vy_temp[1] = sy - 14;
    vx_temp[2] = sx + 15; vy_temp[2] = sy - 30;
    vx_temp[3] = sx ; vy_temp[3] = sy - 28;
    desenhar_poligono(vx_temp, vy_temp, 4, 3);

    /* 5. Abertura da Boca (Preto na quina frontal) */
    vx_temp[0] = sx + 5; vy_temp[0] = sy - 10;
    vx_temp[1] = sx + 30; vy_temp[1] = sy - 14;
    vx_temp[2] = sx + 25; vy_temp[2] = sy - 20;
    vx_temp[3] = sx + 17; vy_temp[3] = sy - 18;
    desenhar_poligono(vx_temp, vy_temp, 4, 0);

    /* 6. Olho direito */
    vx_temp[0] = sx + 4.5;  vy_temp[0] = sy - 37.0; // Topo
    vx_temp[1] = sx + 9.5;  vy_temp[1] = sy - 35.5; // Topo-Direita
    vx_temp[2] = sx + 11.5; vy_temp[2] = sy - 30.0; // Direita (adjacente ao outro círculo)
    vx_temp[3] = sx + 9.5;  vy_temp[3] = sy - 24.5; // Base-Direita
    vx_temp[4] = sx + 4.5;  vy_temp[4] = sy - 23.0; // Base
    vx_temp[5] = sx - 0.5;  vy_temp[5] = sy - 24.5; // Base-Esquerda
    vx_temp[6] = sx - 2.5;  vy_temp[6] = sy - 30.0; // Esquerda
    vx_temp[7] = sx - 0.5;  vy_temp[7] = sy - 35.5; // Topo-Esquerda
    desenhar_poligono(vx_temp, vy_temp, 8, 10);

    // Círculo menor alinhado à direita dentro do segundo círculo
    vx_temp[0] = sx + 6.0;  vy_temp[0] = sy - 35.0; // Topo
    vx_temp[1] = sx + 9.5;  vy_temp[1] = sy - 34.0; // Topo-Direita
    vx_temp[2] = sx + 11.0; vy_temp[2] = sy - 30.0; // Direita
    vx_temp[3] = sx + 9.5;  vy_temp[3] = sy - 26.0; // Base-Direita
    vx_temp[4] = sx + 6.0;  vy_temp[4] = sy - 25.0; // Base
    vx_temp[5] = sx + 2.5;  vy_temp[5] = sy - 26.0; // Base-Esquerda
    vx_temp[6] = sx + 1.0;  vy_temp[6] = sy - 30.0; // Esquerda
    vx_temp[7] = sx + 2.5;  vy_temp[7] = sy - 34.0; // Topo-Esquerda
    desenhar_poligono(vx_temp, vy_temp, 8, 15);

    // Círculo bem menor, deslocado para a direita (mesmo ajuste proporcional do anterior)
    vx_temp[0] = sx + 6.5;  vy_temp[0] = sy - 32.5; // Topo
    vx_temp[1] = sx + 8.0;  vy_temp[1] = sy - 32.0; // Topo-Direita
    vx_temp[2] = sx + 8.5;  vy_temp[2] = sy - 30.0; // Direita
    vx_temp[3] = sx + 8.0;  vy_temp[3] = sy - 28.0; // Base-Direita
    vx_temp[4] = sx + 6.5;  vy_temp[4] = sy - 27.5; // Base
    vx_temp[5] = sx + 5.0;  vy_temp[5] = sy - 28.0; // Base-Esquerda
    vx_temp[6] = sx + 4.5;  vy_temp[6] = sy - 30.0; // Esquerda
    vx_temp[7] = sx + 5.0;  vy_temp[7] = sy - 32.0; // Topo-Esquerda
    desenhar_poligono(vx_temp, vy_temp, 8, 0);

    /* 7. Perna Dianteira Direita */
    vx_temp[0] = sx - 3; vy_temp[0] = sy - 8;
    vx_temp[1] = sx + 5; vy_temp[1] = sy - 6;
    vx_temp[2] = sx - 4; vy_temp[2] = sy + 8;
    vx_temp[3] = sx - 10; vy_temp[3] = sy + 14;
    desenhar_poligono(vx_temp, vy_temp, 4, 10);

    vx_temp[0] = sx + 5; vy_temp[0] = sy - 6;
    vx_temp[1] = sx - 4; vy_temp[1] = sy + 8;
    vx_temp[2] = sx + 3; vy_temp[2] = sy + 5;
    desenhar_poligono(vx_temp, vy_temp, 3, 2);

    vx_temp[0] = sx - 4; vy_temp[0] = sy + 8;
    vx_temp[1] = sx + 3; vy_temp[1] = sy + 5;
    vx_temp[2] = sx + 15; vy_temp[2] = sy + 15;
    vx_temp[3] = sx + 15; vy_temp[3] = sy + 20;
    desenhar_poligono(vx_temp, vy_temp, 4, 10);

    vx_temp[0] = sx - 10; vy_temp[0] = sy + 14;
    vx_temp[1] = sx - 4; vy_temp[1] = sy + 8;
    vx_temp[2] = sx + 15; vy_temp[2] = sy + 20;
    desenhar_poligono(vx_temp, vy_temp, 3, 2);

    vx_temp[0] = sx + 15; vy_temp[0] = sy + 15;
    vx_temp[1] = sx + 15; vy_temp[1] = sy + 20;
    vx_temp[2] = sx + 20; vy_temp[2] = sy + 22;
    vx_temp[3] = sx + 30; vy_temp[3] = sy + 15;
    desenhar_poligono(vx_temp, vy_temp, 4, 10);

    /* 8. Perna Traseira - Coxa Dobra Pata */
    vx_temp[0] = sx - 20; vy_temp[0] = sy;
    vx_temp[1] = sx - 25; vy_temp[1] = sy - 5;
    vx_temp[2] = sx - 45; vy_temp[2] = sy - 17;
    vx_temp[3] = sx - 50; vy_temp[3] = sy + 5;
    vx_temp[4] = sx - 40; vy_temp[4] = sy - 10;
    desenhar_poligono(vx_temp, vy_temp, 5, 11);

    vx_temp[0] = sx - 20; vy_temp[0] = sy;
    vx_temp[1] = sx - 40; vy_temp[1] = sy;
    vx_temp[2] = sx - 45; vy_temp[2] = sy + 5;
    vx_temp[3] = sx - 50; vy_temp[3] = sy + 5;
    vx_temp[4] = sx - 40; vy_temp[4] = sy - 10;
    desenhar_poligono(vx_temp, vy_temp, 5, 10);

    vx_temp[0] = sx - 45; vy_temp[0] = sy + 5;
    vx_temp[1] = sx - 50; vy_temp[1] = sy + 5;
    vx_temp[2] = sx - 57; vy_temp[2] = sy + 14;
    vx_temp[3] = sx - 45; vy_temp[3] = sy + 18;
    desenhar_poligono(vx_temp, vy_temp, 4, 10);
}



int main()
{
    abrir_graficos();
    while (!kbhit())
    {
        desenhar_Cena_Isolada();
        if (tela_vga != NULL)
            memcpy(tela_vga, buffer_tela, 64000);
        delay(16);
    }
    fechar_graficos();
    return 0;
}