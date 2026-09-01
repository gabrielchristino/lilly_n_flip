#include <windows.h>
#include <stdio.h>
#include <conio.h>
#include <math.h>
#include <mmsystem.h>

#pragma comment(lib, "winmm.lib")

unsigned char buffer_splash[11025 / 3 + 44]; // ~300ms

void preparar_som_splash() {
    int taxa = 11025;
    int duracao_amostras = (int)(taxa * 0.25f); // 250ms
    
    buffer_splash[0] = 'R'; buffer_splash[1] = 'I'; buffer_splash[2] = 'F'; buffer_splash[3] = 'F';
    int tamanho_total = duracao_amostras + 36;
    memcpy(&buffer_splash[4], &tamanho_total, 4);
    buffer_splash[8] = 'W'; buffer_splash[9] = 'A'; buffer_splash[10] = 'V'; buffer_splash[11] = 'E';
    buffer_splash[12] = 'f'; buffer_splash[13] = 'm'; buffer_splash[14] = 't'; buffer_splash[15] = ' ';
    int tam_fmt = 16; memcpy(&buffer_splash[16], &tam_fmt, 4);
    short formato = 1; memcpy(&buffer_splash[20], &formato, 2);
    short canais = 1; memcpy(&buffer_splash[22], &canais, 2);
    memcpy(&buffer_splash[24], &taxa, 4);
    memcpy(&buffer_splash[28], &taxa, 4);
    short block_align = 1; memcpy(&buffer_splash[32], &block_align, 2);
    short bits = 8; memcpy(&buffer_splash[34], &bits, 2);
    buffer_splash[36] = 'd'; buffer_splash[37] = 'a'; buffer_splash[38] = 't'; buffer_splash[39] = 'a';
    memcpy(&buffer_splash[40], &duracao_amostras, 4);
    
    unsigned char* amostras = buffer_splash + 44;

    for (int i = 0; i < duracao_amostras; i++) {
        float t = (float)i / taxa;
        float progresso = (float)i / duracao_amostras;
        
        // MOVIMENTO DA ONDA: A frequência sobe e desce em formato de arco (curva de seno)
        // Começa em 150Hz, sobe para 400Hz no meio e desce para 180Hz
        float oscilacao = sinf(progresso * 3.1415f); 
        float frequencia = 150.0f + (oscilacao * 250.0f);
        
        // Onda principal de líquido (corpo da água)
        float onda = sinf(2.0f * 3.1415f * frequencia * t);
        
        // Um respingo curto de ruído bem no começo para dar a textura de água batendo
        float ruido = ((float)(rand() % 1000) / 500.0f) - 1.0f;
        float envelope_ruido = expf(-progresso * 20.0f); // some quase instantaneamente
        
        // Envelope geral do som (abre e fecha suavemente)
        float envelope = sinf(progresso * 3.1415f);

        // Mistura: 80% o corpo da onda subindo/descendo e 20% o respingo inicial
        float sinal = (onda * 0.8f + ruido * 0.2f * envelope_ruido) * envelope * 100.0f;
        
        int valor = 128 + (int)sinal;
        if (valor < 0) valor = 0;
        if (valor > 255) valor = 255;
        
        amostras[i] = (unsigned char)valor;
    }
}

int main() {
    SetConsoleOutputCP(65001);

    printf("========================================\n");
    printf("   LABORATÓRIO DE SPLASH (ONDA ELÁSTICA) \n");
    printf("========================================\n");
    printf(" Pressione [ESPAÇO] para tocar o Splash\n");
    printf(" Pressione [ESC] para sair\n");
    printf("----------------------------------------\n\n");

    preparar_som_splash();

    int rodando = 1;
    while (rodando) {
        if (_kbhit()) {
            int tecla = _getch();

            if (tecla == 27) { // ESC
                rodando = 0;
                break;
            }

            if (tecla == ' ') {
                PlaySound((LPCSTR)buffer_splash, NULL, SND_MEMORY | SND_ASYNC);
                printf("Splash tocado!\n");
            }
        }
        Sleep(10);
    }

    return 0;
}