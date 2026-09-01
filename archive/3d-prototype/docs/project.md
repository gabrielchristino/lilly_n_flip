Contexto do Projeto: Jogo 3D "Sapo no Brejo" (C + Win32 API)
Objetivo: Desenvolvimento de um motor 3D "do zero" em C puro, utilizando a Win32 API para renderização rasterizada, sem engines externas.

1. Pipeline de Produção:

Modelagem: Blender. Todos os objetos possuem pivô centralizado e transformações zeradas (Ctrl+A) para garantir consistência no 0,0,0 local.

Conversão de Ativos: Script Python (converter.py) que processa arquivos .obj, sanitiza nomes (para compatibilidade com macros #define do C), e gera automaticamente headers (.h) com vetores e índices de faces, finalizando com um models.h que agrupa todos os modelos.

2. Arquitetura do Motor:

Renderização: Rasterizador próprio que aplica transformações (Local -> World -> Câmera).

Câmera: Projeção 3D com inclinação vertical (Pitch) e rotação horizontal (Yaw) para obter a perspectiva isométrica da arte de referência.

Z-Buffer (Painter's Algorithm): Ordenação de faces por profundidade (qsort por zDepth) para resolver a sobreposição de polígonos.

Performance: Implementação de Double Buffering (BitBlt + memDC) para eliminar o flickering (piscar) da tela.

3. Mecânicas de Jogo:

Sapo: Modelo composto de múltiplas partes (corpo, 8 pernas, língua) renderizadas em uma única chamada de DrawModel para manter a integridade visual (evita clipping incorreto).

Língua: Animação procedural via máquina de estados (0 parado, 1 esticando, -1 retraindo) com detecção de colisão baseada em distância (sqrtf de vetores).

Moscas (IA e Spawner):

Limite máximo de 5 instâncias.

Movimentação oscilatória (sin/cos) no espaço 3D.

Spawner automático: se ativas <= 2, repopula até 5.

4. Estado Atual:

Cenário montado com profundidade correta (taboas, tronco, lillypad, lótus, moscas).

Sapo posicionado centralizado sobre a vitória-régia.

Loop de jogo funcional com deltaTime fixo para estabilidade.

Compilação nativa Windows operante.

5. Ignore a pasta bkp