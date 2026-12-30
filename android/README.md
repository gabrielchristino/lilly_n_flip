# Lilly & Flip para Android

Usa o mesmo código C de `../gba` (lógica, desenho e música). Aqui fica só o que faz o papel do
hardware do GBA: `port.c` (paleta, save, som, tela) e o app em Java (tela, toque, controle).
Mudou o jogo em `gba/`? É só compilar de novo.

## Compilar

Precisa de JDK 17+, Android SDK (plataforma 37.2), NDK 30.0.16248370, CMake 4.2.1 e Ninja no PATH.
Crie `local.properties` com `sdk.dir=...`. Se `gba/build/assets.c` não existir, o build chama
`gen.py` (Python 3 com numpy).

```
./gradlew assembleRelease     # APK em app/build/outputs/apk/release
./gradlew bundleRelease       # AAB para a Play Store
```

Sem `keystore.properties` o app sai assinado com a **chave de teste** (`debug`), que a Play Store não
aceita. Para publicar, crie a sua chave e o arquivo (nenhum dos dois vai para o Git):

```
storeFile=lilly.jks
storePassword=...
keyAlias=lilly
keyPassword=...
```

## Controles

Na partida: ◀ ▶ à esquerda (segure para pular mais alto), TONGUE à direita (mira sozinha: primeiro à frente, depois em cima).
Não precisa acertar o desenho: cada metade da tela vale para o botão mais perto. Nos menus, toque
direto no sapo, no modo, no chapéu, no som ou nas letras do recorde.

`Layout.java` calcula tudo a partir do espaço livre e da densidade, sem casos por aparelho.
O jogo roda só deitado: os 240x160 do GBA ficam no centro e `port.c` desenha mais lagoa dos lados,
até preencher a tela.

Também funciona com controle Bluetooth/USB ou teclado (setas, Z/espaço = A, X = B, Enter = START,
Tab = SELECT, Q = L, W = R). O botão voltar pausa; de novo, vai para o menu.

## Testar no PC

`tools/sim.c` roda o jogo sem Android, com roteiro ou teclas ao acaso, e grava telas e som:

```
gcc -DPORT -I../gba -funsigned-char -fno-strict-aliasing tools/sim.c ../gba/video.c ../gba/build/assets.c -o sim
```
