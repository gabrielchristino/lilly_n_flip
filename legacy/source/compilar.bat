@echo off
cls
:: Configura os caminhos do GCC cruzado do DOS no Windows
set PATH=C:\djgpp\bin;%PATH%
set GCC_EXEC_PREFIX=C:\djgpp\lib\gcc\

:: Adicionada a flag de compatibilidade e segurança bruta -fno-stack-protector
i586-pc-msdosdjgpp-g++ -O2 -fno-stack-protector -o jogo.exe main_16.c

if %errorlevel% equ 0 (
    echo Compilado com sucesso nativamente!
    echo Agora abra o DOSBox e digite JOGO.EXE
) else (
    echo Erro na compilacao. Verifique o codigo do main_16.c
    pause
)
