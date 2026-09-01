BITS 16
ORG 0x100 ; Padrão para executáveis .COM do DOS

; =============================================================================
; MAPA DE MEMÓRIA CRU
; =============================================================================
linha_y          equ 0x7E00 ; dw
last_tick        equ 0x7E02 ; db
cx_elipse        equ 0x7E04 ; dw
cy_elipse        equ 0x7E06 ; dw
rx_elipse        equ 0x7E08 ; dw
ry_elipse        equ 0x7E0A ; dw

jogo_start:
    cld
    xor ax, ax
    mov ds, ax
    mov es, ax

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
    mov ax, 0xA000
    mov es, ax                  

    call renderiza_fundo_fiel
    call renderiza_ondas_fiel
    call renderiza_vitoria_regia

    ; ESC para sair (Código 0x01)
    in al, 0x60
    cmp al, 0x01
    je encerra_jogo

    ; Sincronização de 16ms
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
; RENDERIZAÇÃO DO CENÁRIO DE FUNDO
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

    mov al, 0x00                
    mov cx, 6400                
    rep stosb
    ret

renderiza_ondas_fiel:
    mov word [cx_elipse], 160
    mov word [cy_elipse], 135   

    mov word [rx_elipse], 30
    mov word [ry_elipse], 8
    call desenha_elipse_matematica

    mov word [rx_elipse], 50
    mov word [ry_elipse], 13
    call desenha_elipse_matematica

    mov word [rx_elipse], 70
    mov word [ry_elipse], 18
    call desenha_elipse_matematica

    mov word [rx_elipse], 90
    mov word [ry_elipse], 23
    call desenha_elipse_matematica
    ret

desenha_elipse_matematica:
    pusha
    mov word [0x7E20], 0            

.loop_x:
    mov ax, word [0x7E20]           
    imul ax                         
    mov bx, word [ry_elipse]
    imul bx                         
    mov si, ax                      

    mov ax, word [rx_elipse]
    imul ax                         
    mov bp, ax                      

    mov ax, si
    xor dx, dx
    div bp                          
    
    mov bx, word [ry_elipse]
    sub bx, ax                      
    mov si, bx                      

    mov ax, word [0x7E20]
    xor dx, dx
    mov cx, 3
    div cx
    cmp dx, 2                       
    je .avanca_passo

    ; Traçado Inferior Grosso
    mov ax, word [cy_elipse]
    add ax, si
    imul ax, 320
    add ax, word [cx_elipse]
    mov di, ax
    mov bx, word [0x7E20]
    mov byte [es:di+bx], 26         
    mov byte [es:di+bx+320], 26     
    neg bx
    mov byte [es:di+bx], 26         
    mov byte [es:di+bx+320], 26     

    ; Traçado Superior Grosso
    mov ax, word [cy_elipse]
    sub ax, si
    imul ax, 320
    add ax, word [cx_elipse]
    mov di, ax
    mov bx, word [0x7E20]
    mov byte [es:di+bx], 26         
    mov byte [es:di+bx+320], 26     
    neg bx
    mov byte [es:di+bx], 26         
    mov byte [es:di+bx+320], 26     

.avanca_passo:
    inc word [0x7E20]
    mov ax, word [0x7E20]
    cmp ax, word [rx_elipse]
    jle .loop_x

    popa
    ret

; =============================================================================
; RENDERIZADOR DO SPRITE DA VITÓRIA-RÉGIA (ESTABILIZADO E COM ESPESSURA VERTICAL)
; =============================================================================
renderiza_vitoria_regia:
    pusha
    
    push ds
    mov ax, cs
    mov ds, ax                  
    mov si, sprite_lillypad     
    
    ; Altura lógica: 9 linhas. Y inicial: 131.
    mov bp, 9                   ; BP controla o loop vertical de linhas do sprite
    mov dx, 131                 ; DX guarda a linha física Y da tela

.loop_linha:
    mov cx, 31                  ; CX controla as colunas (31 pixels por linha)
    mov bx, 145                 ; BX guarda a coluna física X na tela

.loop_pixel:
    lodsb                       ; Carrega o pixel em AL e avança SI
    cmp al, 0                   
    je .pula_pixel              
    
    ; Cálculo linear puro: DI = Y * 320 + X
    push dx
    mov ax, dx
    imul ax, 320
    add ax, bx
    mov di, ax
    pop dx
    
    mov byte [es:di], al        ; Pinta o pixel original
    mov byte [es:di+320], al    ; DUP VERTICAL: Garante folha encorpada de 2px de altura

.pula_pixel:
    inc bx                      ; Próximo X físico
    loop .loop_pixel

    add dx, 2                   ; Salta 2 linhas físicas na tela (porque duplicamos a espessura)
    dec bp                      
    jnz .loop_linha

    pop ds                      
    popa
    ret

; =============================================================================
; SEÇÃO DE DADOS: SPRITE EM BITMAP COMPACTO (31x9)
; =============================================================================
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