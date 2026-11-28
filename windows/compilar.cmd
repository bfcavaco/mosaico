@echo off
rem Compila o Mosaico e atualiza o Mosaico.zip (mosaico.exe + LEIA-ME.txt) para partilhar.
rem Correr numa "Developer Command Prompt" do Visual Studio, dentro da pasta do Mosaico.
cd /d "%~dp0"
cl /nologo /O2 /EHsc /std:c++17 /utf-8 mosaico.cpp /link /SUBSYSTEM:WINDOWS || exit /b 1
powershell -NoProfile -Command "Compress-Archive -Force -Path 'mosaico.exe','LEIA-ME.txt' -DestinationPath 'Mosaico.zip'" || exit /b 1
echo Mosaico.zip atualizado.
