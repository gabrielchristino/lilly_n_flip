@echo off
cls
:: Configura os caminhos do GCC cruzado do DOS no Windows
set PATH=C:\djgpp\bin;%PATH%
set GCC_EXEC_PREFIX=C:\djgpp\lib\gcc\

:: Adicionada a flag de compatibilidade e segurança bruta -fno-stack-protector
i586-pc-msdosdjgpp-g++ -O2 -fno-stack-protector -o seletor.exe seletor.c

if %errorlevel% equ 0 (
    echo Compilado com sucesso nativamente!
    echo Agora abra o DOSBox e digite SELETOR.EXE
) else (
    echo Erro na compilacao. Verifique o codigo do seletor.c
    pause
)
