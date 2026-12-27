# Lilly & Flip para Game Boy Advance

Port de `legacy/source/main_win32.c`. A ROM pronta é `lilly_n_flip.gba`.

Compilar: `apt install gcc-arm-none-eabi libnewlib-arm-none-eabi python3-numpy` e `make`.
Para testar a partir de uma fase: `make clean && make EXTRA=-DSTART_STAGE=4`.

| Botão | Ação |
|---|---|
| ← → | Pular (segure para pular mais alto; no ar, corrige a direção) |
| A ou B | Língua / confirmar |
| ↑ + A | Língua mirando para cima |
| ↑ ↓ | Escolher Flip ou Lilly (menu) |
| START | Começar / pausar |
| SELECT | Sobre (menu) |
| L / R | Liga e desliga efeitos / música |

## Como funciona

- **Fases:** cada fase pede um número de moscas (`S2 3/8` no placar). Ao completar, chega o
  **chefe jacaré**: ele se aproxima da folha, treme e dá o bote. Acerte a língua nele enquanto
  está parado na borda; se você estiver perto do lado dele na hora do bote, ele morde.
- **Céu:** dia, tarde, pôr do sol, anoitecer e noite; da fase 6 em diante, chuva (a folha fica
  mais escorregadia).
- **Combos:** moscas seguidas sem levar dano aumentam o multiplicador (`X2`…`X5`).
  A **mosca dourada** (fase 2+) vale 50 e conta como duas.
- **Power-ups** (bolhas que caem, pegue com a língua): `S` escudo (aguenta um golpe),
  `T` língua longa, `M` ímã de moscas.
- **Perigos:** troncos (2 a partir da fase 3, 3 a partir da 6), garça que mergulha onde aparece a
  mira pontilhada (fase 2+), vento (fase 3+), jacaré de surpresa (fase 3+) e peixe que salta por
  cima da folha (fase 4+).
- A língua tem alcance limitado; errar deixa ela um tempo sem uso.

## Arquivos

- `gen.py`: extrai paleta, fonte, polígonos e músicas do código original e sintetiza os sons.
- `main.c`: jogo; `video.c`: rasterizador (Mode 4); `audio.c`: Direct Sound.
- O recorde é gravado em SRAM.
