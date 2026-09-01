@echo off
setlocal
pushd "%~dp0.."
cls
echo Compilando o jogo nativamente para o Windows...

gcc -O2 -Isrc src\main_win32.c src\engine.c -o build\jogo.exe -lgdi32 -luser32 -lkernel32 -lwinmm -lm

if %errorlevel% equ 0 (
    echo.
    echo =================================================
    echo  Compilado com sucesso!
    echo  O arquivo 'build\jogo.exe' e 100%% nativo do Windows.
    echo =================================================
) else (
    echo.
    echo Erro na compilacao.
    pause
)
popd
endlocal
