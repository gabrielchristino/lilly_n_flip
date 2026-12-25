# Lilly & Flip para Game Boy Advance

Port de `legacy/source/main_win32.c`. A ROM pronta é `lilly_n_flip.gba`.

Compilar: `apt install gcc-arm-none-eabi libnewlib-arm-none-eabi python3-numpy` e `make`.

| Botão | Ação |
|---|---|
| ← → | Pular |
| A ou B | Língua / confirmar |
| ↑ ↓ | Escolher Flip ou Lilly (menu) |
| START | Começar / pausar |
| SELECT | Sobre (menu) |
| L / R | Liga e desliga efeitos / música |

- `gen.py`: extrai paleta, fonte, polígonos e músicas do código original e sintetiza os sons.
- `main.c`: jogo; `video.c`: rasterizador (Mode 4); `audio.c`: Direct Sound.
- O recorde é gravado em SRAM.
