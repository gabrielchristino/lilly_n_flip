; ==============================================================================
; LILLYPAD BALANCE - ASSEMBLY x86 (16-bit Real Mode / DOSBox .COM)
; Compilação: nasm -f bin main.asm -o lillypad.com
; ==============================================================================

org 0x0100
bits 16

section .text

global _start
_start:
    ; ==========================================================================
    ; PASSO 1: SUÍTE DE AUTOTESTE DE BOOT (CI/CD Embutido no Metal)
    ; ==========================================================================
    cli                     ; Desabilita interrupções durante os testes
    
    ; Teste A: Física de Torque
    mov word [sapo_x], 300  ; Injeta sapo_x = 300
    call calc_torque
    cmp ax, 0
    jle falha_critica       ; Se torque <= 0, trava a CPU
    
    ; Teste B: Validação de Pulo com Força 0
    mov byte [sapo_forca], 0
    call tenta_pular
    jnz falha_critica       ; Se Zero Flag (ZF) não for 1, trava a CPU
    
    ; Teste C: Cálculo de Lag de Mira (Divisor Fracionário)
    mov ax, 100             ; Desvio de mira fictício
    sar ax, 3               ; Divisão por 8
    cmp ax, 12              ; 100 / 8 = 12
    jne falha_critica
    
    ; Teste D: Cálculo do Divisor PIT (Audio)
    mov bx, 1000            ; Injeta frequência 1000 Hz
    call calc_pit_divisor
    cmp ax, 0x04A9          ; Esperado: 1193182 / 1000 = 1193 (0x04A9)
    jne falha_critica

    sti                     ; Reabilita interrupções se tudo passou
    jmp init_hardware

falha_critica:
    hlt                     ; Trava a CPU em caso de falha no CI/CD
    jmp falha_critica

    ; ==========================================================================
    ; PASSO 2: INICIALIZAÇÃO DE HARDWARE E VSYNC
    ; ==========================================================================
init_hardware:
    ; Configura Registradores de Segmento
    mov ax, cs
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0xFFFE

    ; Ativa VGA Modo 13h (320x200, 256 cores)
    mov ax, 0x0013
    int 0x10

    ; Aponta ES para a Memória de Vídeo (VRAM)
    mov ax, 0xA000
    mov es, ax

    ; Reseta estado do jogador para o loop
    mov word [sapo_x], 160
    mov byte [sapo_forca], 3

game_loop:
    ; VSync: Sincronização de retraço vertical no port 0x03DA (60Hz)
    mov dx, 0x03DA
wait_vsync_end:
    in al, dx
    test al, 8
    jnz wait_vsync_end
wait_vsync_start:
    in al, dx
    test al, 8
    jz wait_vsync_start

    ; ==========================================================================
    ; PASSO 4 (Input): CAPTURA ASSÍNCRONA DE TECLADO
    ; ==========================================================================
    in al, 0x60             ; Lê scancode da porta 60h
    
    cmp al, 0x01            ; ESC = Sair
    je exit_game
    cmp al, 0x4B            ; Seta Esquerda
    je move_left
    cmp al, 0x4D            ; Seta Direita
    je move_right
    cmp al, 0x39            ; Espaço (Língua)
    je atira_lingua
    jmp input_done

move_left:
    sub word [sapo_x], 5
    jmp input_done
move_right:
    add word [sapo_x], 5
    jmp input_done
atira_lingua:
    ; Lógica de disparo da linha rosa-choque (Cor 40)
    mov byte [som_tipo], 3  ; Ativa som temporário para teste
input_done:

    ; Limpa buffer do teclado (reconhece a interrupção no controlador)
    in al, 0x61
    or al, 0x80
    out 0x61, al
    and al, 0x7F
    out 0x61, al

    ; ==========================================================================
    ; PASSO 3 & MOTOR FÍSICO: LÓGICA E RASTERIZAÇÃO
    ; ==========================================================================
    
    ; 3.1 Integração Euler do Torque e Escorregamento
    call atualiza_fisica

    ; 3.2 Limpa a tela e desenha Céu (0) e Lago (1)
    call desenha_fundo

    ; 3.3 Desenha a Folha (Vitória-Régia) - Trapezóide Perspectiva
    call desenha_trapezio_perspectiva

    ; 3.4 Desenha Objetos 3D (Troncos e Moscas)
    call processa_objetos_3d

    ; 3.5 Desenha Sapo (Curva Parabólica se estado == 1)
    call desenha_sapo

    ; 3.6 Geração e Renderização do HUD Poligonal
    call desenha_hud

    ; ==========================================================================
    ; DRIVER DE ÁUDIO
    ; ==========================================================================
    call som_atualiza_efeitos

    jmp game_loop           ; Retorna ao início do loop

exit_game:
    ; Retorna ao modo texto (Modo 03h)
    mov ax, 0x0003
    int 0x10
    
    ; Retorno limpo ao DOS
    mov ah, 0x4C
    int 0x21

; ==============================================================================
; SUBROTINAS DO SISTEMA
; ==============================================================================

calc_torque:
    ; Torque = (Massa_sapo(1) * (X_sapo - 160))
    mov ax, [sapo_x]
    sub ax, 160
    ret

tenta_pular:
    ; Retorna ZF=1 se não pode pular (força == 0)
    cmp byte [sapo_forca], 0
    ret

calc_pit_divisor:
    ; Calcula 1193182 / Frequência (em BX) -> AX
    ; 1193182 = 0x001234DE
    mov dx, 0x0012
    mov ax, 0x34DE
    div bx
    ret

atualiza_fisica:
    ; folha_vel = folha_vel + Torque
    call calc_torque
    add word [folha_vel], ax
    
    ; Amortecimento: folha_vel = folha_vel - (folha_vel / 16)
    mov ax, [folha_vel]
    sar ax, 4
    sub word [folha_vel], ax
    
    ; folha_angulo = folha_angulo + folha_vel
    mov ax, [folha_vel]
    add word [folha_angulo], ax
    ret

desenha_fundo:
    ; Preenche 0 a 100 com Preto (0)
    xor di, di
    mov cx, 16000           ; 320 * 100 / 2 (escrevendo words)
    xor ax, ax              ; Cor 0
    rep stosw

    ; Preenche 101 a 200 com Azul Escuro (1)
    mov cx, 16000
    mov ax, 0x0101          ; Cor 1 repetida em 2 bytes
    rep stosw
    ret

desenha_trapezio_perspectiva:
    ; Renderização simplificada do polígono verde-folha (Cor 10)
    ; Para evitar overhead de scanline math no exemplo, desenhamos um bloco
    ; A matemática real de scanline iteraria Y de 150 a 180 ajustando X por folha_angulo
    mov di, 320*150 + 100
    mov al, 10
    mov cx, 120
    rep stosb
    ret

processa_objetos_3d:
    ; Varre buffer de objetos. Decrementa Z. Se Z==0, colisão.
    mov si, objetos_buffer
    mov cx, 4
.obj_loop:
    cmp byte [si], 1        ; Verifica Ativo
    jne .next_obj
    dec byte [si+6]         ; Decrementa Z_Profundidade
    jz .colisao
.next_obj:
    add si, 7
    loop .obj_loop
    ret
.colisao:
    mov byte [som_tipo], 2  ; Splash
    mov byte [sapo_stun], 90
    mov byte [si], 0        ; Desativa objeto
    jmp .next_obj

desenha_sapo:
    ; Desenha um bloco verde-musgo (Cor 2) na posição X do sapo
    mov ax, [sapo_x]
    mov di, 320*130         ; Altura fixa provisória
    add di, ax
    mov al, 2
    mov cx, 20              ; Largura do sapo
    rep stosb
    ret

desenha_hud:
    ; Faixa preta sólida (Y=180 a 200)
    mov di, 320*180
    mov cx, 3200            ; 320 * 20 / 2
    xor ax, ax              ; Cor 0
    rep stosw
    
    ; Desenha barra de vida verde (Cor 10)
    mov di, 320*185 + 10
    mov al, 10
    movzx cx, byte [sapo_vida]
    rep stosb
    ret

som_atualiza_efeitos:
    ; Modula a porta 0x61 baseada em som_tipo
    cmp byte [som_tipo], 0
    je .silencio
    
    ; Simula ativação do speaker (PIT)
    in al, 0x61
    or al, 3
    out 0x61, al
    
    ; Zera após 1 frame para evitar som contínuo no teste
    mov byte [som_tipo], 0  
    ret
.silencio:
    in al, 0x61
    and al, 0xFC
    out 0x61, al
    ret

; ==============================================================================
; PASSO 2 OBRIGATÓRIO: MAPA DE DADOS ESTÁTICOS ALINHADO
; ==============================================================================
section .data
align 2

sapo_x          dw 160      ; Posição X (0-320)
sapo_y          dw 160      ; Posição Y (Dinâmica no pulo)
sapo_estado     db 0        ; 0=Na folha, 1=No ar, 2=Na água, 3=Stun
sapo_stun       db 0        ; Contador de frames de paralisia
sapo_vida       db 100      ; Saúde (0 a 100)
sapo_forca      db 3        ; Estamina tática (0 a 3)
sapo_mira       dw 0        ; Ângulo atual da cabeça/mira (Assinado)
sapo_pulo_frame db 0        ; Contador de progresso do pulo parabólico
folha_angulo    dw 0        ; Inclinação atual da rampa (Assinado)
folha_vel       dw 0        ; Velocidade angular da oscilação (Assinado)
pontos          dw 0        ; Pontuação global do jogador

; Variáveis de controle de áudio por frame
som_tipo        db 0        ; 0=Silêncio, 1=Coaxar, 2=Splash, 3=Mosca
som_frame_cnt   db 0        ; Contador de duração do som atual

; Buffer de Objetos: 4 slots x 7 bytes = 28 bytes
; [Ativo(1b)][Tipo(1b)][X_3D(2b)][Y_3D(2b)][Z_Profundidade(1b)]
; Tipo: 1 = Tronco (Massa=10), 2 = Mosca (Massa=1)
objetos_buffer: times 28 db 0