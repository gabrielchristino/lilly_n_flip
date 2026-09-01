#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <conio.h>
#include <dos.h>
#include <sys/nearptr.h>
#include <time.h>

unsigned char *tela_vga = NULL;
static unsigned char buffer_tela[64000];

/* Estrutura para armazenar os valores RGB atuais (0 a 63) de cada índice VGA */
typedef struct {
    int r, g, b;
} CorRGB;

CorRGB paleta_atual[256];

/* Posição atual do cursor na grade (0 a 15 para X e Y) */
int cursor_x = 0;
int cursor_y = 0;

/* Canal RGB selecionado para edição (0 = Vermelho, 1 = Verde, 2 = Azul) */
int canal_ativo = 0; 

void definir_cor_vga(int indice, int r, int g, int b)
{
    if (r < 0) r = 0; if (r > 63) r = 63;
    if (g < 0) g = 0; if (g > 63) g = 63;
    if (b < 0) b = 0; if (b > 63) b = 63;

    paleta_atual[indice].r = r;
    paleta_atual[indice].g = g;
    paleta_atual[indice].b = b;

    outportb(0x03C8, indice);
    outportb(0x03C9, r);
    outportb(0x03C9, g);
    outportb(0x03C9, b);
}

void inicializar_paleta_padrao()
{
    int linha, coluna, indice;
    
    for (linha = 0; linha < 16; linha++)
    {
        for (coluna = 0; coluna < 16; coluna++)
        {
            indice = (linha * 16) + coluna;
            int r = 0, g = 0, b = 0;

            if (linha < 8)
            {
                if (coluna < 8)
                {
                    r = (coluna * 8);
                    g = (linha * 4);
                    b = ((7 - coluna) * 4);
                }
                else
                {
                    int c_rel = coluna - 8;
                    r = 32 + (c_rel * 4);
                    g = 16 + (linha * 5);
                    b = (7 - c_rel) * 2;
                }
            }
            else
            {
                int l_rel = linha - 8;
                if (coluna < 8)
                {
                    r = coluna * 4;
                    g = l_rel * 6;
                    b = 32 + (l_rel * 4);
                }
                else
                {
                    int c_rel = coluna - 8;
                    r = 16 + (l_rel * 4) + (c_rel * 2);
                    g = 24 + (l_rel * 4) + (c_rel * 2);
                    b = 40 + (l_rel * 3);
                }
            }
            
            if (r > 63) r = 63; if (r < 0) r = 0;
            if (g > 63) g = 63; if (g < 0) g = 0;
            if (b > 63) b = 63; if (b < 0) b = 0;
            
            definir_cor_vga(indice, r, g, b);
        }
    }
    
    /* Cantos e ajustes finos */
    definir_cor_vga(0, 0, 0, 0);       
    definir_cor_vga(255, 63, 63, 63);  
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
    inicializar_paleta_padrao();
}

void fechar_graficos()
{
    __asm__ __volatile__("int $0x10" : : "a"(0x0003));
    __djgpp_nearptr_disable();
}

void desenhar_retangulo(int x, int y, int largura, int altura, unsigned char cor)
{
    int px, py;
    for (py = 0; py < altura; py++)
    {
        for (px = 0; px < largura; px++)
        {
            int cx = x + px;
            int cy = y + py;
            if (cx >= 0 && cx < 320 && cy >= 0 && cy < 200)
            {
                buffer_tela[(cy * 320) + cx] = cor;
            }
        }
    }
}

void desenhar_interface()
{
    int x, y, i;
    int tamanho_bloco = 9;
    int inicio_x = 10;
    int inicio_y = 10;

    /* Limpa a tela com cinza escuro (índice 56 ou cor fixa) */
    memset(buffer_tela, 0, 64000);

    /* 1. Desenha a Grade 16x16 de Cores */
    for (y = 0; y < 16; y++)
    {
        for (x = 0; x < 16; x++)
        {
            int indice_cor = (y * 16) + x;
            int px = inicio_x + (x * (tamanho_bloco + 1));
            int py = inicio_y + (y * (tamanho_bloco + 1));

            desenhar_retangulo(px, py, tamanho_bloco, tamanho_bloco, indice_cor);

            /* Desenha uma borda branca ao redor do cursor selecionado */
            if (x == cursor_x && y == cursor_y)
            {
                desenhar_retangulo(px - 1, py - 1, tamanho_bloco + 2, 1, 16);
                desenhar_retangulo(px - 1, py + tamanho_bloco, tamanho_bloco + 2, 1, 16);
                desenhar_retangulo(px - 1, py, 1, tamanho_bloco, 16);
                desenhar_retangulo(px + tamanho_bloco, py, 1, tamanho_bloco, 16);
            }
        }
    }

    /* 2. Painel Lateral de Informações / Edição */
    int painel_x = 190;
    int painel_y = 10;
    int indice_selecionado = (cursor_y * 16) + cursor_x;

    /* Caixa de Amostra Grande da Cor Selecionada */
    desenhar_retangulo(painel_x, painel_y, 110, 40, indice_selecionado);
    /* Borda da amostra */
    desenhar_retangulo(painel_x - 1, painel_y - 1, 112, 1, 16);
    desenhar_retangulo(painel_x - 1, painel_y + 40, 112, 1, 16);
    desenhar_retangulo(painel_x - 1, painel_y, 1, 41, 16);
    desenhar_retangulo(painel_x + 110, painel_y, 1, 41, 16);
}

int main()
{
    int rodando = 1;
    int tecla;

    abrir_graficos();

    while (rodando)
    {
        desenhar_interface();

        if (tela_vga != NULL)
            memcpy(tela_vga, buffer_tela, 64000);

        tecla = getch();
        if (tecla == 0 || tecla == 0xE0)
        {
            tecla = getch();
            /* Navegação na Grade pelas Setas */
            if (tecla == 72) { cursor_y--; if (cursor_y < 0) cursor_y = 15; } // Cima
            if (tecla == 80) { cursor_y++; if (cursor_y > 15) cursor_y = 15; } // Baixo
            if (tecla == 75) { cursor_x--; if (cursor_x < 0) cursor_x = 15; } // Esquerda
            if (tecla == 77) { cursor_x++; if (cursor_x > 15) cursor_x = 15; } // Direita
        }
        else
        {
            int indice_sel = (cursor_y * 16) + cursor_x;
            CorRGB cor = paleta_atual[indice_sel];

            /* Alterna o canal ativo com as teclas R, G, B */
            if (tecla == 'r' || tecla == 'R') canal_ativo = 0;
            if (tecla == 'g' || tecla == 'G') canal_ativo = 1;
            if (tecla == 'b' || tecla == 'B') canal_ativo = 2;

            /* Ajusta os valores com '+' / '-' ou 'w'/'s' */
            int passo = 1;
            if (tecla == '+' || tecla == 'w' || tecla == 'W')
            {
                if (canal_ativo == 0) cor.r += passo;
                if (canal_ativo == 1) cor.g += passo;
                if (canal_ativo == 2) cor.b += passo;
            }
            if (tecla == '-' || tecla == 's' || tecla == 'S')
            {
                if (canal_ativo == 0) cor.r -= passo;
                if (canal_ativo == 1) cor.g -= passo;
                if (canal_ativo == 2) cor.b -= passo;
            }

            /* Aplica a alteração na VGA imediatamente */
            definir_cor_vga(indice_sel, cor.r, cor.g, cor.b);

            /* Tecla Enter (13) para imprimir no console o código pronto */
            if (tecla == 13)
            {
                fechar_graficos();
                printf("\n[COPIA] Definicao para o indice %d:\n", indice_sel);
                printf("definir_cor_vga(%d, %d, %d, %d);\n\n", indice_sel, cor.r, cor.g, cor.b);
                printf("Pressione qualquer tecla para voltar ao seletor...");
                getch();
                abrir_graficos();
            }

            /* Tecla ESC (27) para sair */
            if (tecla == 27)
            {
                rodando = 0;
            }
        }
    }

    fechar_graficos();
    return 0;
}