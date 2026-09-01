BITS 16
ORG 0x100

; =============================================================================
; ENGINE DE MALHAS 2D - V1 (NÚCLEO E BACKBUFFER)
; =============================================================================

start:
    ; Configura segmento extra apontando para a memória logo acima do nosso código
    ; CS = Segmento do Código. Somamos 0x1000 (4096 parágrafos = 64KB) para o Backbuffer
    mov ax, cs
    add ax, 0x1000
    mov word [BackBufferSeg], ax

    call VideoInit
    call PaletteInit

; =============================================================================
; GAME LOOP
; =============================================================================
GameLoop:
    call ClearBuffer

    ; --- DESENHA A MALHA DA VITÓRIA-RÉGIA ---
    mov si, LeafMesh            ; SI aponta para os dados da folha
    mov ax, 160                 ; X Central da tela (320 / 2)
    mov bx, 100                 ; Y Central da tela (200 / 2)
    mov cl, 1                   ; Escala 1x
    call DrawMesh

    call PresentBuffer

    ; --- INPUT BÁSICO (Porta 60h) ---
    in al, 0x60
    cmp al, 0x01                ; Código ESC
    je EndGame

    ; Delay para segurar os FPS (aprox 60fps)
    mov ah, 0x86
    mov cx, 0x0000
    mov dx, 0x3E80
    int 0x15

    jmp GameLoop

EndGame:
    call VideoShutdown
    mov ah, 0x4C
    xor al, al
    int 0x21

; =============================================================================
; VÍDEO & MEMÓRIA
; =============================================================================
VideoInit:
    mov ax, 0x0013
    int 0x10
    ret

VideoShutdown:
    mov ax, 0x0003
    int 0x10
    ret

PaletteInit:
    mov dx, 0x03C8
    mov al, 60                  ; Cor 60: Verde Escuro
    out dx, al
    mov dx, 0x03C9
    mov al, 6
    out dx, al
    mov al, 32
    out dx, al
    mov al, 10
    out dx, al

    mov dx, 0x03C8
    mov al, 61                  ; Cor 61: Verde Claro
    out dx, al
    mov dx, 0x03C9
    mov al, 12
    out dx, al
    mov al, 53
    out dx, al
    mov al, 16
    out dx, al
    ret

ClearBuffer:
    mov es, word [BackBufferSeg]
    xor di, di
    xor al, al                  ; Cor 0 (Preto)
    mov cx, 32000               ; Limpa de 2 em 2 bytes (32000 words = 64000 bytes)
    rep stosw
    ret

PresentBuffer:
    push ds
    mov ds, word [BackBufferSeg] ; DS = BackBuffer
    mov ax, 0xA000
    mov es, ax                  ; ES = Memória de Vídeo Real
    xor si, si
    xor di, di
    mov cx, 32000               ; Copia 32000 words (64000 bytes) em uma tacada só
    rep movsw
    pop ds
    ret

; =============================================================================
; MATEMÁTICA RÁPIDA & RASTERIZADOR
; =============================================================================

GetPixelOffset:
    push bx
    push dx
    mov dx, bx                  ; DX = Y
    shl bx, 8                   ; BX = Y * 256
    shl dx, 6                   ; DX = Y * 64
    add bx, dx                  ; BX = (Y*256) + (Y*64)
    add bx, ax                  ; BX += X
    mov di, bx                  ; Joga o resultado em DI
    pop dx
    pop bx
    ret

HLine:
    pusha
    mov es, word [BackBufferSeg]
    call GetPixelOffset
    mov al, dl
    rep stosb
    popa
    ret

PutPixel:
    pusha
    cmp ax, 0
    jl .skip
    cmp ax, 319
    jg .skip
    cmp bx, 0
    jl .skip
    cmp bx, 199
    jg .skip

    mov es, word [BackBufferSeg]
    call GetPixelOffset
    mov al, dl
    mov byte [es:di], al
.skip:
    popa
    ret

; Algoritmo de Bresenham Clássico Otimizado (GitHub Demoscene Standard)
; Entrada: AX=X0, BX=Y0, CX=X1, DX=Y1, CurrentColor=Cor
DrawLine:
    push ax
    push bx
    push cx
    push dx
    push si
    push di
    push bp

    mov dl, byte [CurrentColor]

    ; DX_val = abs(X1 - X0)
    mov si, cx
    sub si, ax
    jge .dx_pos
    neg si
.dx_pos:
    mov [LineDX], si

    ; DY_val = abs(Y1 - Y0)
    mov di, dx
    sub di, bx
    jge .dy_pos
    neg di
.dy_pos:
    mov [LineDY], di

    ; SX = (X0 < X1) ? 1 : -1
    mov bp, 1
    cmp ax, cx
    jl .sx_ok
    mov bp, -1
.sx_ok:
    mov [LineSX], bp

    ; SY = (Y0 < Y1) ? 1 : -1
    mov bp, 1
    cmp bx, dx
    jl .sy_ok
    mov bp, -1
.sy_ok:
    mov [LineSY], bp

    ; err = DX_val - DY_val
    mov si, [LineDX]
    sub si, [LineDY]
    mov [LineErr], si

.bress_loop:
    call PutPixel

    ; Se X0 == X1 e Y0 == Y1,termina
    cmp ax, cx
    jne .bress_step
    cmp bx, dx
    je .bress_done

.bress_step:
    mov bp, [LineErr]
    shl bp, 1                   ; e2 = 2 * err

    ; if (e2 > -DY_val)
    mov si, [LineDY]
    neg si
    cmp bp, si
    jle .check_y

    ; err -= DY_val
    mov si, [LineDY]
    sub [LineErr], si
    ; X0 += SX
    mov si, [LineSX]
    add ax, si

.check_y:
    ; if (e2 < DX_val)
    mov si, [LineDX]
    cmp bp, si
    jge .bress_loop

    ; err += DX_val
    mov si, [LineDX]
    add [LineErr], si
    ; Y0 += SY
    mov si, [LineSY]
    add bx, si
    jmp .bress_loop

.bress_done:
    pop bp
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    ret

FillTriangle:
    pusha
    popa
    ret

; =============================================================================
; SISTEMA DE MALHAS & TRANSFORMAÇÕES 2D
; =============================================================================

DrawMesh:
    pusha
    mov word [ObjX], ax
    mov word [ObjY], bx

    mov bp, si                  ; BP aponta para a malha
    mov ax, word [bp]           ; VertexCount
    mov dx, word [bp+2]         ; FaceCount
    
    lea bx, [bp+4]              ; Início dos vértices
    mov cx, ax
    shl cx, 2                   ; Cada vértice ocupa 4 bytes (dw x, dw y)
    lea si, [bp+4]
    add si, cx                  ; SI aponta para as Faces

    mov word [FacesPtr], si
    mov word [RemainingFaces], dx

.face_loop:
    mov si, word [FacesPtr]
    mov al, byte [si+3]         ; Cor da face
    mov byte [CurrentColor], al

    movzx ax, byte [si]         ; Índice V1
    movzx cx, byte [si+1]       ; Índice V2
    movzx dx, byte [si+2]       ; Índice V3

    add word [FacesPtr], 4

    ; Recupera V1 (X, Y)
    lea bx, [bp+4]
    shl ax, 2
    add bx, ax
    mov ax, word [bx]
    add ax, word [ObjX]
    mov si, word [bx+2]
    add si, word [ObjY]
    push ax
    push si

    ; Recupera V2 (X, Y)
    lea bx, [bp+4]
    shl cx, 2
    add bx, cx
    mov ax, word [bx]
    add ax, word [ObjX]
    mov si, word [bx+2]
    add si, word [ObjY]
    push ax
    push si

    ; Recupera V3 (X, Y)
    lea bx, [bp+4]
    shl dx, 2
    add bx, dx
    mov ax, word [bx]
    add ax, word [ObjX]
    mov si, word [bx+2]
    add si, word [ObjY]

    ; P3 em AX, SI | P2 na pilha | P1 na pilha
    pop di                      ; Y2
    pop cx                      ; X2
    
    ; Desenha a aresta P2 -> P3
    push ax                     ; Salva X3
    push si                     ; Salva Y3
    call DrawLine
    
    ; Restaura P3 e desenha P1 -> P2
    pop di                      ; Y3
    pop cx                      ; X3
    pop bx                      ; Y2
    pop ax                      ; X2
    push cx                     ; Salva X3
    push di                     ; Salva Y3
    call DrawLine

    pop si                      ; Restaura Y3
    pop ax                      ; Restaura X3

    dec word [RemainingFaces]
    jnz .face_loop

    popa
    ret

; =============================================================================
; DADOS, TABELAS E MODELOS (ESTRITAMENTE NO FINAL DO ARQUIVO)
; =============================================================================

SinTable:
    db   0,  1,  3,  4,  6,  7,  9, 10, 12, 14, 15, 17, 18, 20, 21, 23
    db  24, 25, 27, 28, 30, 31, 32, 34, 35, 36, 38, 39, 40, 41, 42, 44
    db  45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 55, 56, 57, 58, 58
    db  59, 59, 60, 60, 61, 61, 61, 62, 62, 62, 62, 62, 63, 63, 63, 63
    db  63, 63, 63, 63, 63, 62, 62, 62, 62, 62, 61, 61, 61, 60, 60, 59
    db  59, 58, 58, 57, 56, 55, 55, 54, 53, 52, 51, 50, 49, 48, 47, 46
    db  45, 44, 42, 41, 40, 39, 38, 36, 35, 34, 32, 31, 30, 28, 27, 25
    db  24, 23, 21, 20, 18, 17, 15, 14, 12, 10,  9,  7,  6,  4,  3,  1
    db   0, -1, -3, -4, -6, -7, -9,-10,-12,-14,-15,-17,-18,-20,-21,-23
    db -24,-25,-27,-28,-30,-31,-32,-34,-35,-36,-38,-39,-40,-41,-42,-44
    db -45,-46,-47,-48,-49,-50,-51,-52,-53,-54,-55,-55,-56,-57,-58,-58
    db -59,-59,-60,-60,-61,-61,-61,-62,-62,-62,-62,-62,-63,-63,-63,-63
    db -63,-63,-63,-63,-63,-62,-62,-62,-62,-62,-61,-61,-61,-60,-60,-59
    db -59,-58,-58,-57,-56,-55,-55,-54,-53,-52,-51,-50,-49,-48,-47,-46
    db -45,-44,-42,-41,-40,-39,-38,-36,-35,-34,-32,-31,-30,-28,-27,-25
    db -24,-23,-21,-20,-18,-17,-15,-14,-12,-10, -9, -7, -6, -4, -3, -1

LeafMesh:
    dw 12
    dw 14

    dw -30, -10
    dw -15, -18
    dw   0, -20
    dw  20, -18
    dw  35, -10
    dw  35,  10
    dw  20,  18
    dw   0,  20
    dw -15,  18
    dw -30,  10
    dw -10,  -3
    dw -10,   3

    db 0, 1, 10, 60
    db 1, 2, 10, 61
    db 2, 10, 11, 61
    db 2, 3, 11, 61
    db 3, 4, 11, 60
    db 4, 5, 11, 60
    db 5, 6, 11, 60
    db 6, 7, 11, 61
    db 7, 8, 11, 61
    db 8, 9, 10, 60
    db 9, 0, 10, 60
    db 2, 7, 11, 61
    db 7, 2, 10, 61
    db 0, 9, 8,  60

BackBufferSeg    dw 0
CurrentColor     db 0
ObjX             dw 0
ObjY             dw 0
FacesPtr         dw 0
RemainingFaces   dw 0

; Variáveis locais auxiliares do Bresenham para evitar conflito de pilha
LineDX           dw 0
LineDY           dw 0
LineSX           dw 0
LineSY           dw 0
LineErr          dw 0