#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>

/* --- VARIÁVEIS GLOBAIS DO SISTEMA WINDOWS --- */
HWND hwnd;
HDC hdc;
BITMAPINFO bmi;
static unsigned char buffer_tela[64000];
int jogo_rodando = 1;

/* ARRAYS DE SUPORTE DO PREENCHEDOR DE POLIGONOS */
static int left_x[200];
static int right_x[200];
static int vx_temp[15];
static int vy_temp[15];

RGBQUAD paleta_vga[256];

/* --- ESTADO DO TESTE DO JACARÉ --- */
float jacare_x = 160.0f;
float jacare_y = 100.0f;
int jacare_direcao = 1;   // 1 = vindo da esquerda (olhando para a direita), -1 = vindo da direita (olhando para a esquerda)
int jacare_estado = 1;    // 1 = nadando, 2 = dando bote
int jacare_timer_bote = 20;

void definir_cor_vga(int indice, int r, int g, int b) {
    if (r < 0) r = 0; if (r > 63) r = 63;
    if (g < 0) g = 0; if (g > 63) g = 63;
    if (b < 0) b = 0; if (b > 63) b = 63;

    paleta_vga[indice].rgbRed   = (unsigned char)((r * 255) / 63);
    paleta_vga[indice].rgbGreen = (unsigned char)((g * 255) / 63);
    paleta_vga[indice].rgbBlue  = (unsigned char)((b * 255) / 63);
    paleta_vga[indice].rgbReserved = 0;
}

void configurar_paleta() {
    for (int i = 0; i < 256; i++) definir_cor_vga(i, 0, 0, 0);
    
    definir_cor_vga(1, 63, 63, 63); // Branco (olho)
    definir_cor_vga(2, 20, 20, 20); // preto
    definir_cor_vga(204, 12, 45, 15);
    definir_cor_vga(206, 4,  20, 6);
    definir_cor_vga(207, 35, 55, 20);
    
    // Fundo azul de teste
    for (int i = 240; i <= 244; i++) {
        definir_cor_vga(i, 0, 15 + (i - 240) * 5, 35 + (i - 240) * 5);
    }
}

void desenhar_poligono(int *vx, int *vy, int n, unsigned char cor) {
    int min_y = 200, max_y = 0, i, y;
    for (i = 0; i < n; i++) {
        if (vy[i] < min_y) min_y = vy[i];
        if (vy[i] > max_y) max_y = vy[i];
    }
    if (min_y < 0) min_y = 0;
    if (max_y >= 200) max_y = 199;
    if (min_y > max_y) return;

    for (y = min_y; y <= max_y; y++) {
        left_x[y] = 320;
        right_x[y] = -1;
    }

    for (i = 0; i < n; i++) {
        int next = (i + 1) % n;
        int x1 = vx[i], y1 = vy[i];
        int x2 = vx[next], y2 = vy[next];
        if (y1 == y2) continue;
        if (y1 > y2) {
            int tx = x1; x1 = x2; x2 = tx;
            int ty = y1; y1 = y2; y2 = ty;
        }
        for (y = y1; y <= y2; y++) {
            if (y >= 0 && y < 200) {
                int x = x1 + (x2 - x1) * (y - y1) / (y2 - y1);
                if (x < left_x[y]) left_x[y] = x;
                if (x > right_x[y]) right_x[y] = x;
            }
        }
    }

    for (y = min_y; y <= max_y; y++) {
        int xs = left_x[y], xe = right_x[y];
        if (xs < 0) xs = 0;
        if (xe >= 320) xe = 319;
        for (i = xs; i <= xe; i++)
            buffer_tela[(y * 320) + i] = cor;
    }
}

/* --- SPRITE DO JACARÉ COM ESPELHAMENTO CORRIGIDO (-direcao) --- */
void desenhar_jacare_sprite(float x, float y, int estado, int direcao, int timer_bote) {
    int cx = (int)x;
    int cy = (int)y;
    
    int offset_x = 0;
    if (estado == 2) {
        int avanco = (20 - abs(20 - timer_bote));
        offset_x = avanco * direcao;
    }

    int jx = cx + offset_x;
    int jy = cy;

    // Usamos -direcao para inverter os eixos X quando vier da esquerda para a direita, corrigindo a orientação do rosto
    int dir_espelho = -direcao;

    #define JX(val) (jx + (int)((val) * dir_espelho))
    #define JY(val) (jy + (val))

    // Polígono 1 (Cor ID: 204)
    vx_temp[0] = JX(-20); vy_temp[0] = JY(4);
    vx_temp[1] = JX(-19); vy_temp[1] = JY(14);
    vx_temp[2] = JX(-14); vy_temp[2] = JY(17);
    vx_temp[3] = JX(-10); vy_temp[3] = JY(13);
    vx_temp[4] = JX(-6);  vy_temp[4] = JY(17);
    vx_temp[5] = JX(0);   vy_temp[5] = JY(11);
    vx_temp[6] = JX(2);   vy_temp[6] = JY(16);
    vx_temp[7] = JX(8);   vy_temp[7] = JY(10);
    vx_temp[8] = JX(14);  vy_temp[8] = JY(15);
    vx_temp[9] = JX(40);  vy_temp[9] = JY(7);
    vx_temp[10] = JX(22); vy_temp[10] = JY(-3);
    desenhar_poligono(vx_temp, vy_temp, 11, 204);

    // Polígono 2 (Cor ID: 207)
    vx_temp[0] = JX(22);  vy_temp[0] = JY(-3);
    vx_temp[1] = JX(-20); vy_temp[1] = JY(4);
    vx_temp[2] = JX(-22); vy_temp[2] = JY(-2);
    vx_temp[3] = JX(-40); vy_temp[3] = JY(-5);
    vx_temp[4] = JX(3);   vy_temp[4] = JY(-9);
    desenhar_poligono(vx_temp, vy_temp, 5, 207);

    // Polígono 3 (Cor ID: 206)
    vx_temp[0] = JX(23);  vy_temp[0] = JY(-4);
    vx_temp[1] = JX(14);  vy_temp[1] = JY(-16);
    vx_temp[2] = JX(6);   vy_temp[2] = JY(-13);
    vx_temp[3] = JX(5);   vy_temp[3] = JY(-2);
    desenhar_poligono(vx_temp, vy_temp, 4, 206);

    // Polígono 4 (Cor ID: 206)
    vx_temp[0] = JX(-8);  vy_temp[0] = JY(-9);
    vx_temp[1] = JX(-4);  vy_temp[1] = JY(-19);
    vx_temp[2] = JX(6);   vy_temp[2] = JY(-20);
    vx_temp[3] = JX(9);   vy_temp[3] = JY(-16);
    desenhar_poligono(vx_temp, vy_temp, 4, 206);

    // Polígono 5 (Cor ID: 1 - Olho)
    vx_temp[0] = JX(9);   vy_temp[0] = JY(-11);
    vx_temp[1] = JX(10);  vy_temp[1] = JY(-6);
    vx_temp[2] = JX(17);  vy_temp[2] = JY(-7);
    vx_temp[3] = JX(15);  vy_temp[3] = JY(-11);
    desenhar_poligono(vx_temp, vy_temp, 4, 1);

    // Polígono 6 (Cor ID: 206)
    vx_temp[0] = JX(-40); vy_temp[0] = JY(-5);
    vx_temp[1] = JX(-41); vy_temp[1] = JY(11);
    vx_temp[2] = JX(-19); vy_temp[2] = JY(23);
    vx_temp[3] = JX(-21); vy_temp[3] = JY(-1);
    desenhar_poligono(vx_temp, vy_temp, 4, 206);

    #undef JX
    #undef JY
}

void processar_tecla(int tecla) {
    if (tecla == VK_LEFT) {
        jacare_direcao = 1;  // Vindo da esquerda
    } else if (tecla == VK_RIGHT) {
        jacare_direcao = -1; // Vindo da direita
    } else if (tecla == VK_SPACE) {
        jacare_estado = (jacare_estado == 1) ? 2 : 1;
        jacare_timer_bote = 20;
    }
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
        case WM_DESTROY:
            jogo_rodando = 0;
            PostQuitMessage(0);
            return 0;
        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE) DestroyWindow(hwnd);
            else processar_tecla((int)wParam);
            return 0;
    }
    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    WNDCLASS wc = {0};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = "TesteJacareClass";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.style = CS_OWNDC; 
    RegisterClass(&wc);

    hwnd = CreateWindowEx(0, "TesteJacareClass", "Teste de Ajuste Fino - Jacare", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                          CW_USEDEFAULT, CW_USEDEFAULT, 660, 440, NULL, NULL, hInstance, NULL);

    hdc = GetDC(hwnd);

    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = 320;
    bmi.bmiHeader.biHeight = -200; 
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 24; 
    bmi.bmiHeader.biCompression = BI_RGB;

    configurar_paleta();

    MSG msg;
    while (jogo_rodando) {
        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                jogo_rodando = 0;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }

        if (!jogo_rodando) break;

        // Limpa tela com fundo de água
        for (int ry = 0; ry < 200; ry++) {
            unsigned char c = (ry < 100) ? 240 : 244;
            memset(&buffer_tela[ry * 320], c, 320);
        }

        // Desenha o jacaré no centro para calibração
        desenhar_jacare_sprite(jacare_x, jacare_y, jacare_estado, jacare_direcao, jacare_timer_bote);

        static RGBTRIPLE buffer_rgb[320 * 200];
        for (int i = 0; i < 320 * 200; i++) {
            unsigned char idx = buffer_tela[i];
            buffer_rgb[i].rgbtRed   = paleta_vga[idx].rgbRed;
            buffer_rgb[i].rgbtGreen = paleta_vga[idx].rgbGreen;
            buffer_rgb[i].rgbtBlue  = paleta_vga[idx].rgbBlue;
        }

        RECT rect;
        GetClientRect(hwnd, &rect);
        StretchDIBits(hdc, 0, 0, rect.right, rect.bottom, 0, 0, 320, 200, buffer_rgb, &bmi, DIB_RGB_COLORS, SRCCOPY);

        Sleep(16);
    }

    ReleaseDC(hwnd, hdc);
    return 0;
} 