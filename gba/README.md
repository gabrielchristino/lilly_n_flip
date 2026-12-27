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
| ← → no menu | Modo fases ou infinito |
| B no menu | Trocar de chapéu (depois de liberar um) |
| START | Começar / pausar |
| SELECT | Desafios e depois Sobre (menu); pula o tutorial (jogo) |
| START na tela de desafios | Rever o tutorial |
| L / R | Liga e desliga efeitos / música |

## Como funciona

- **Tutorial:** na primeira partida, cada passo espera você fazer a ação: pular para a direita, ver a folha
  inclinar, pular de volta para equilibrar, pegar uma mosca, mirar para cima e desviar de um tronco pela sombra.
  No tutorial a folha não vira e não se perde vida. Depois de concluído, ele fica gravado e não aparece mais.
- **Dois sapos:** Flip pula mais alto, mas pesa mais na folha e tem língua curta (`JUMP+`).
  Lilly tem a língua mais longa e pesa menos, mas pula mais baixo e fica tonta por mais tempo (`REACH+`).
- **Fases:** cada fase pede um número de moscas (`S2 3/8` no placar) e termina com um chefe, em rodízio:
  - **jacaré:** treme e dá o bote; acerte a cabeça dele;
  - **garça gigante:** mergulha, fica com o bico preso na folha e só então pode levar a língua;
  - **tartaruga:** levanta um lado da folha; acerte a cabeça dela;
  - **sapo rival:** fica na folhinha da direita e rouba moscas; acerte enquanto ele está com a língua para fora.
- **Recorde por fase:** aparece no início da fase como `BEST`.
- **Modo infinito:** não tem chefes. A dificuldade sobe a cada 30 s (`LV`) e o céu muda a cada 45 s. O recorde é guardado à parte.
- **Avisos:**
  - uma sombra mostra onde o tronco vai cair, e uma seta no topo avisa antes de ele aparecer;
  - a barrinha no topo mostra a inclinação da folha;
  - a borda da folha fica vermelha e toca um bipe quando ela está quase virando;
  - cada perigo tem seu próprio som.
- **Pontos extras:**
  - **por um triz:** passar raspando por um tronco dá bônus;
  - pegar mosca **no ar** vale o dobro;
  - a língua num tronco próximo **rebate** ele para longe.
- **Combos:** moscas seguidas sem levar dano aumentam o multiplicador (`X2`…`X5`).
  A **mosca dourada** (fase 2+) vale 50 e conta como duas.
- **Power-ups** (bolhas que caem; pegue com a língua): `S` escudo, `T` língua longa, `M` ímã de moscas.
- **Perigos:** troncos (2 a partir da fase 3, 3 a partir da 6), garça (2+), vento (3+), jacaré
  de surpresa (3+), peixe (4+) e chuva (6+).
- **Céu:** dia, tarde, pôr do sol, anoitecer (com vagalumes) e noite (com música própria).
- **Desafios** (SELECT no menu): cada um libera um chapéu: coroa, cartola, flor, boné, faixa e mago.

## Arquivos

- `gen.py`: extrai paleta, fonte, polígonos e músicas do código original e sintetiza os sons.
- `main.c`: jogo; `video.c`: rasterizador (Mode 4); `audio.c`: Direct Sound.
- Recordes, chapéus e desafios ficam gravados em SRAM (formato `LNF3`, que ainda lê saves antigos).
