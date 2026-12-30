@echo off
rem Pasa todas las pruebas del motor de voz y del filtro. Usalo despues de cada cambio. Antes, compilar.cmd
cd /d "%~dp0src"
set T=%TEMP%\dubhuv_pruebas
if not exist "%T%\cfg" mkdir "%T%\cfg"
g++ -specs=endfile.specs -DPRUEBA -std=c++17 -O2 -s -static -shared apo\filtro.cpp voz.cpp "%TEMP%\dubhuv_rn\*.o" apo\filtro.def -o "%T%\Filtro.dll" -lole32 -luuid || exit /b 1
g++ -specs=endfile.specs -w -std=c++17 -O2 -static -municode -ffunction-sections -Wl,--gc-sections -I. pruebas\banco.cpp voz.cpp "%TEMP%\dubhuv_rn\*.o" -o "%T%\banco.exe" -lole32 -luuid -lpsapi || exit /b 1
rem Con bibliotecas falsas en su carpeta, Dubhub tiene que arrancar igual: solo usa las de Windows
if exist "%T%\falsas" rmdir /s /q "%T%\falsas"
mkdir "%T%\falsas" || exit /b 1
copy /y ..\Dubhub.exe "%T%\falsas" >nul || exit /b 1
for %%d in (bcrypt cfgmgr32 dwmapi dxva2 hid iphlpapi version winhttp winmm) do copy /y "%T%\Filtro.dll" "%T%\falsas\%%d.dll" >nul || exit /b 1
powershell -NoProfile -Command "$p = Start-Process '%T%\falsas\Dubhub.exe' '--perfiles perfiles.txt' -WorkingDirectory '%T%\falsas' -PassThru; $null = $p.Handle; $b = $p.WaitForExit(20000); if (-not $b) { $p.Kill() }; if ($b -and $p.ExitCode -eq 0) { 'bien  no carga bibliotecas falsas' } else { 'FALLO carga bibliotecas falsas'; exit 1 }" || exit /b 1
"%T%\banco.exe" "%T%\Filtro.dll" "%T%\cfg" "%cd%\pruebas\voz.f32"
