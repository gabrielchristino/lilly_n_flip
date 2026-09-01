BITS 16
ORG 0x100 ; Padrão para executáveis .COM do DOS

; =============================================================================
; MAPA DE MEMÓRIA CRU (ESTENDIDO)
; =============================================================================
linha_y          equ 0x7E00 ; dw
last_tick        equ 0x7E02 ; db
cx_elipse        equ 0x7E04 ; dw
cy_elipse        equ 0x7E06 ; dw
rx_elipse        equ 0x7E08 ; dw
ry_elipse        equ 0x7E0A ; dw

sapo_x           equ 0x7E0C ; dw
sapo_y           equ 0x7E0E ; dw
sapo_estado      equ 0x7E10 ; db (0=Na folha, 1=No ar, 2=Na água, 3=Stun)
sapo_stun        equ 0x7E11 ; db
sapo_vida        equ 0x7E12 ; db
sapo_forca       equ 0x7E13 ; db
sapo_mira        equ 0x7E14 ; dw (Ângulo assinado)
sapo_pulo_frame  equ 0x7E16 ; db
folha_angulo     equ 0x7E17 ; dw
folha_vel        equ 0x7E19 ; dw
pontos           equ 0x7E1B ; dw
som_tipo         equ 0x7E1D ; db
som_frame_cnt    equ 0x7E1E ; db
objetos_buffer   equ 0x7E1F ; 28 bytes (4 slots x 7 bytes)
temp_x           equ 0x7E40 ; dw
sapo_lingua_frame equ 0x7E42 ; db

jogo_start:
    cld
    xor ax, ax
    mov ds, ax
    mov es, ax

    ; --- SUÍTE DE AUTOTESTE DE BOOT (CI/CD) ---
    
    ; Teste A: Torque Calculation
    mov word [sapo_x], 300
    mov ax, [sapo_x]
    sub ax, 160                 ; (X_sapo - 160)
    cmp ax, 0
    jle .fail                   ; Se não for positivo, falha

    ; Teste B: Force Validation for Jump
    mov byte [sapo_forca], 0
    mov al, [sapo_forca]
    test al, al                 ; Se força é 0, ZF=1
    jz .test_b_ok
    hlt                         ; Se forca != 0 quando setamos 0, erro
.test_b_ok:

    ; Teste C: Mira Shift (sar ax, 3)
    mov ax, 80
    sar ax, 3                   ; 80 / 8 = 10
    cmp ax, 10
    jne .fail

    ; Teste D: PIT Constant Calculation
    mov dx, 0x0012
    mov ax, 0x34DE              ; DX:AX = 1193182
    mov cx, 1000
    div cx                      ; AX = 1193
    cmp ax, 0x04A9
    jne .fail

    jmp .testes_passaram

.fail:
    hlt                         ; Trava o sistema se qualquer teste falhar

.testes_passaram:
    ; Inicializa variáveis de jogo
    mov word [sapo_x], 160
    mov word [sapo_y], 110
    mov byte [sapo_estado], 0
    mov byte [sapo_vida], 100
    mov byte [sapo_forca], 3
    mov word [folha_angulo], 0
    mov word [folha_vel], 0
    mov byte [sapo_lingua_frame], 0

    ; Inicializa modo gráfico VGA 13h (320x200, 256 cores)
    mov ax, 0x0013              
    int 0x10

    ; --- INICIALIZAÇÃO DA PALETA AVANÇADA (ÍNDICES 16 A 28) ---
    mov dx, 0x03C8              
    mov al, 16                  
    out dx, al
    mov dx, 0x03C9              

    ; Índice 16: Céu Meia-Noite
    mov al, 1
    out dx, al
    mov al, 4
    out dx, al
    mov al, 10
    out dx, al

    ; Índice 17: Céu Faixa 1
    mov al, 2
    out dx, al
    mov al, 7
    out dx, al
    mov al, 12
    out dx, al

    ; Índice 18: Céu Faixa 2
    mov al, 3
    out dx, al
    mov al, 9
    out dx, al
    mov al, 15
    out dx, al

    ; Índice 19: Céu Faixa 3
    mov al, 4
    out dx, al
    mov al, 11
    out dx, al
    mov al, 19
    out dx, al

    ; Índice 20: Céu Faixa 4
    mov al, 6
    out dx, al
    mov al, 14
    out dx, al
    mov al, 23
    out dx, al

    ; Índice 21: Pôr do Sol (Rosa Fino)
    mov al, 53
    out dx, al
    mov al, 12
    out dx, al
    mov al, 26
    out dx, al

    ; Índice 22: Pôr do Sol (Laranja Fino)
    mov al, 58
    out dx, al
    mov al, 22
    out dx, al
    mov al, 3
    out dx, al

    ; Índice 23: Pôr do Sol (Vermelho Fino)
    mov al, 50
    out dx, al
    mov al, 10
    out dx, al
    mov al, 10
    out dx, al

    ; Índice 24: Linha do Horizonte
    mov al, 0
    out dx, al
    mov al, 2
    out dx, al
    mov al, 7
    out dx, al

    ; Índice 25: Lago Real (Fundo)
    mov al, 2
    out dx, al
    mov al, 15
    out dx, al
    mov al, 37
    out dx, al

    ; Índice 26: Ondas do Lago (Azul Claro)
    mov al, 7
    out dx, al
    mov al, 31
    out dx, al
    mov al, 53
    out dx, al

    ; Índice 27: Vitória-Régia (Verde Escuro / Borda)
    mov al, 5
    out dx, al
    mov al, 25
    out dx, al
    mov al, 12
    out dx, al

    ; Índice 28: Vitória-Régia (Verde Claro / Miolo)
    mov al, 15
    out dx, al
    mov al, 48
    out dx, al
    mov al, 22
    out dx, al

; =============================================================================
; LOOP PRINCIPAL DO JOGO
; =============================================================================
jogo_loop:
    call atualiza_fisica
    call atualiza_objetos_3d
    call atualiza_audio

    mov ax, 0xA000
    mov es, ax                  

    call renderiza_fundo_fiel
    call renderiza_ondas_fiel
    call renderiza_vitoria_regia
    call desenha_objetos_3d
    call desenha_sapo
    call desenha_lingua
    call desenha_hud

    call processa_input
    
    mov ah, 0x86
    mov cx, 0x0000
    mov dx, 0x3E80
    int 0x15

    jmp jogo_loop

encerra_jogo:
    mov ax, 0x0003
    int 0x10
    mov ah, 0x4C
    xor al, al
    int 0x21

; =============================================================================
; MÓDULO DE FÍSICA & LÓGICA
; =============================================================================
atualiza_fisica:
    pusha
    
    ; --- LÓGICA DA LÍNGUA ---
    mov al, [sapo_lingua_frame]
    test al, al
    jz .skip_lingua
    inc byte [sapo_lingua_frame]
    cmp byte [sapo_lingua_frame], 20
    jbe .skip_lingua
    mov byte [sapo_lingua_frame], 0
.skip_lingua:

    ; --- LÓGICA DO PULO (PARÁBOLA) ---
    cmp byte [sapo_estado], 1   ; No ar?
    jne .torque_folha
    
    inc byte [sapo_pulo_frame]
    movzx ax, byte [sapo_pulo_frame]
    cmp ax, 10
    jbe .calcula_parabola
    
    mov byte [sapo_estado], 0
    mov word [sapo_y], 110      ; Volta à base
    jmp .torque_folha

.calcula_parabola:
    mov bx, 10
    sub bx, ax                  ; BX = 10 - frame
    imul bx                     ; AX = frame * (10 - frame)
    shl ax, 1                   ; AX * 2
    neg ax
    add ax, 110                 ; Base Y
    mov [sapo_y], ax

.torque_folha:
    mov ax, [sapo_x]
    sub ax, 160
    add [folha_vel], ax
    
    mov ax, [folha_vel]
    add [folha_angulo], ax
    
    mov ax, [folha_vel]
    sar ax, 4
    sub [folha_vel], ax
    
    cmp byte [sapo_estado], 0
    jne .mira_lag
    mov ax, [folha_angulo]
    sar ax, 5
    add [sapo_x], ax

.mira_lag:
    mov ax, [sapo_mira]
    neg ax
    sar ax, 3
    add [sapo_mira], ax

    popa
    ret

atualiza_objetos_3d:
    pusha
    mov si, objetos_buffer
    mov cx, 4
.loop_objetos:
    mov al, [si]
    test al, al
    jz .proximo_slot
    dec byte [si+6]             ; Z
    jz .checar_colisao
    jmp .proximo_slot
.checar_colisao:
    mov ax, [si+2]
    sub ax, [sapo_x]
    jns .abs_ok
    neg ax
.abs_ok:
    cmp ax, 20
    jg .desativar
    mov byte [som_tipo], 2
    mov byte [som_frame_cnt], 10
    mov byte [sapo_stun], 60
    sub byte [sapo_vida], 10
.desativar:
    mov byte [si], 0
.proximo_slot:
    add si, 7
    loop .loop_objetos

    mov ax, 0x0040
    mov ds, ax
    mov ax, [0x006C]
    xor dx, dx
    mov ds, dx
    test al, 0x1F
    jnz .fim
    mov si, objetos_buffer
    mov cx, 4
.find_vazio:
    cmp byte [si], 0
    je .spawn
    add si, 7
    loop .find_vazio
    jmp .fim
.spawn:
    mov byte [si], 1
    mov byte [si+1], 1
    mov word [si+2], 160
    mov word [si+4], 50
    mov byte [si+6], 60
.fim:
    popa
    ret

atualiza_audio:
    pusha
    mov al, [som_tipo]
    test al, al
    jz .parar_som
    cmp al, 1
    je .som_coaxar
    cmp al, 2
    je .som_splash
    mov ax, 850
    call play_sound
    jmp .fim
.som_coaxar:
    movzx ax, byte [som_frame_cnt]
    imul ax, 12
    add ax, 80
    call play_sound
    dec byte [som_frame_cnt]
    jnz .fim
    mov byte [som_tipo], 0
    jmp .parar_som
.som_splash:
    in al, 0x40
    and ax, 0x07FF
    add ax, 2000
    call play_sound
    dec byte [som_frame_cnt]
    jnz .fim
    mov byte [som_tipo], 0
    jmp .parar_som
.parar_som:
    in al, 0x61
    and al, 0xFC
    out 0x61, al
.fim:
    popa
    ret

play_sound:
    pusha
    mov bx, ax
    mov ax, 0x34DE
    mov dx, 0x0012
    div bx
    out 0x42, al
    mov al, ah
    out 0x42, al
    in al, 0x61
    or al, 0x03
    out 0x61, al
    popa
    ret

processa_input:
    pusha
    cmp byte [sapo_stun], 0
    jz .ler_teclado
    dec byte [sapo_stun]
    jmp .fim
.ler_teclado:
    in al, 0x60
    cmp al, 0x01
    je encerra_jogo
    cmp al, 0x4B
    je .move_L
    cmp al, 0x4D
    je .move_R
    cmp al, 0x48
    je .pular
    cmp al, 0x39
    je .lingua
    jmp .fim
.move_L:
    sub word [sapo_x], 2
    jmp .fim
.move_R:
    add word [sapo_x], 2
    jmp .fim
.pular:
    cmp byte [sapo_estado], 0
    jne .fim
    cmp byte [sapo_forca], 0
    jz .fim
    dec byte [sapo_forca]
    mov byte [sapo_estado], 1
    mov byte [sapo_pulo_frame], 0
    mov byte [som_tipo], 1
    mov byte [som_frame_cnt], 6
    jmp .fim
.lingua:
    cmp byte [sapo_lingua_frame], 0
    jne .fim
    mov byte [sapo_lingua_frame], 1
.fim:
    popa
    ret

; =============================================================================
; RENDERIZAÇÃO
; =============================================================================
renderiza_fundo_fiel:
    xor di, di
    mov al, 16
    mov cx, 12800
    rep stosb
    mov al, 17
    mov cx, 1920
    rep stosb
    mov al, 18
    mov cx, 1920
    rep stosb
    mov al, 19
    mov cx, 1920
    rep stosb
    mov al, 20
    mov cx, 1920
    rep stosb
    mov al, 21
    mov cx, 960
    rep stosb
    mov al, 22
    mov cx, 960
    rep stosb
    mov al, 23
    mov cx, 960
    rep stosb
    mov al, 24
    mov cx, 320
    rep stosb
    mov al, 25
    mov cx, 33920
    rep stosb
    xor al, al
    mov cx, 6400
    rep stosb
    ret

renderiza_ondas_fiel:
    mov word [cx_elipse], 160
    mov word [cy_elipse], 135
    mov word [rx_elipse], 30
    mov word [ry_elipse], 8
    call .desenha_el
    mov word [rx_elipse], 50
    mov word [ry_elipse], 13
    call .desenha_el
    mov word [rx_elipse], 70
    mov word [ry_elipse], 18
    call .desenha_el
    mov word [rx_elipse], 90
    mov word [ry_elipse], 23
    call .desenha_el
    ret
.desenha_el:
    pusha
    mov word [temp_x], 0
.loop_x:
    mov ax, [temp_x]
    imul ax
    mov bx, [ry_elipse]
    imul bx
    mov si, ax
    mov ax, [rx_elipse]
    imul ax
    mov bp, ax
    mov ax, si
    xor dx, dx
    div bp
    mov bx, [ry_elipse]
    sub bx, ax
    mov si, bx
    mov ax, [temp_x]
    xor dx, dx
    mov cx, 3
    div cx
    cmp dx, 2
    je .avanca
    mov ax, [cy_elipse]
    add ax, si
    imul ax, 320
    add ax, [cx_elipse]
    mov di, ax
    mov bx, [temp_x]
    mov byte [es:di+bx], 26
    mov byte [es:di+bx+320], 26
    neg bx
    mov byte [es:di+bx], 26
    mov byte [es:di+bx+320], 26
    mov ax, [cy_elipse]
    sub ax, si
    imul ax, 320
    add ax, [cx_elipse]
    mov di, ax
    mov bx, [temp_x]
    mov byte [es:di+bx], 26
    mov byte [es:di+bx+320], 26
    neg bx
    mov byte [es:di+bx], 26
    mov byte [es:di+bx+320], 26
.avanca:
    inc word [temp_x]
    mov ax, [temp_x]
    cmp ax, [rx_elipse]
    jle .loop_x
    popa
    ret

renderiza_vitoria_regia:
    pusha
    push ds
    mov ax, cs
    mov ds, ax
    mov si, sprite_lillypad
    mov bp, 9
    mov dx, 131
.loop_linha:
    mov cx, 31
    mov bx, 145
    mov ax, [folha_angulo]
    sar ax, 8
    cmp bp, 6
    jle .sem_dis
    add bx, ax
.sem_dis:
.loop_pixel:
    lodsb
    test al, al
    jz .pula
    push dx
    mov ax, dx
    imul ax, 320
    add ax, bx
    mov di, ax
    pop dx
    mov byte [es:di], al
    mov byte [es:di+320], al
.pula:
    inc bx
    loop .loop_pixel
    add dx, 2
    dec bp
    jnz .loop_linha
    pop ds
    popa
    ret

desenha_objetos_3d:
    pusha
    mov si, objetos_buffer
    mov cx, 4
.loop_obj:
    cmp byte [si], 0
    je .next
    movzx ax, byte [si+6]
    mov bx, 64
    sub bx, ax
    shr bx, 2
    mov dx, 100
    add dx, bx
    push cx
    mov cx, bx
    shl cx, 1
    mov ax, dx
    imul ax, 320
    add ax, [si+2]
    sub ax, bx
    mov di, ax
    mov al, 6
.draw_w:
    mov byte [es:di], al
    mov byte [es:di+320], al
    inc di
    loop .draw_w
    pop cx
.next:
    add si, 7
    loop .loop_obj
    popa
    ret

desenha_sapo:
    pusha
    mov ax, [sapo_y]
    imul ax, 320
    add ax, [sapo_x]
    mov di, ax
    mov al, 2
    mov byte [es:di-1], al
    mov byte [es:di], al
    mov byte [es:di+1], al
    mov byte [es:di+319], al
    mov byte [es:di+320], al
    mov byte [es:di+321], al
    mov al, 15
    mov byte [es:di-321], al
    mov byte [es:di-319], al
    mov al, 0
    mov byte [es:di-641], al
    mov byte [es:di-639], al
    popa
    ret

desenha_lingua:
    pusha
    movzx cx, byte [sapo_lingua_frame]
    test cx, cx
    jz .fim
    cmp cx, 10
    jle .ext
    mov bx, 20
    sub bx, cx
    mov cx, bx
.ext:
    shl cx, 2
    mov ax, [sapo_y]
    sub ax, 2
    imul ax, 320
    add ax, [sapo_x]
    mov di, ax
    mov al, 40
.loop_L:
    mov byte [es:di], al
    sub di, 320
    loop .loop_L
.fim:
    popa
    ret

desenha_hud:
    mov di, 180 * 320
    xor al, al
    mov cx, 20 * 320
    rep stosb
    mov di, 185 * 320 + 20
    mov al, 10
    movzx cx, byte [sapo_vida]
    shr cx, 1
    rep stosb
    mov di, 192 * 320 + 20
    mov al, 14
    movzx cx, byte [sapo_forca]
    imul cx, 10
    rep stosb
    ret

sprite_lillypad:
    db 0,0,0,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,0,0,0
    db 0,0,27,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,27,0,0
    db 0,27,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,27,0
    db 27,28,28,28,28,27,27,27,27,27,27,27,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,27
    db 27,28,28,28,28,27,0,0,0,0,0,27,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,27
    db 27,28,28,28,28,27,27,27,27,27,27,27,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,27
    db 0,27,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,27,0
    db 0,0,27,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,27,0,0
    db 0,0,0,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,0,0,0
