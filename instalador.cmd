@echo off
rem Crea Dubhub-Instalar.exe. Necesita NSIS 3 (makensis en el PATH). Antes, compilar.cmd
cd /d "%~dp0instalador"
makensis -V2 -WX %* dubhub.nsi || exit /b 1
echo Listo: Dubhub-Instalar.exe
