@echo off
rem Pasa todas las pruebas del motor de voz y del filtro. Usalo despues de cada cambio. Antes, compilar.cmd
cd /d "%~dp0src"
set T=%TEMP%\dubhuv_pruebas
if not exist "%T%\cfg" mkdir "%T%\cfg"
g++ -specs=endfile.specs -DPRUEBA -std=c++17 -O2 -s -static -shared apo\filtro.cpp voz.cpp "%TEMP%\dubhuv_rn\*.o" apo\filtro.def -o "%T%\Filtro.dll" -lole32 -luuid || exit /b 1
g++ -specs=endfile.specs -w -std=c++17 -O2 -static -municode -ffunction-sections -Wl,--gc-sections -I. pruebas\banco.cpp voz.cpp "%TEMP%\dubhuv_rn\*.o" -o "%T%\banco.exe" -lole32 -luuid -lpsapi || exit /b 1
"%T%\banco.exe" "%T%\Filtro.dll" "%T%\cfg" "%cd%\pruebas\voz.f32"
