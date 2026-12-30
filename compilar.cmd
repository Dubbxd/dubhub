@echo off
rem Compila Dubhub.exe con MinGW-w64 (g++). Cierra la app antes.
cd /d "%~dp0src"
windres res.rc -O coff -o "%TEMP%\py_res.o" || exit /b 1
if not exist "%TEMP%\dubhuv_rn" mkdir "%TEMP%\dubhuv_rn"
call rnnoise\compilar.cmd "%TEMP%\dubhuv_rn" || exit /b 1
cd /d "%~dp0src"
g++ -specs=endfile.specs -std=c++17 -Os -s -static -municode -mwindows -ffunction-sections -fdata-sections -Wl,--gc-sections,-u,_load_config_used main.cpp catalogo.cpp perfiles.cpp devices.cpp audio.cpp instalar.cpp camara.cpp voz.cpp apps.cpp silencio.cpp teclado.cpp actualizar.cpp imagen.cpp reporte.cpp marcas.cpp botones.cpp tienda.cpp portatil.cpp airpods.cpp auriculares.cpp pilas.cpp "%TEMP%\dubhuv_rn\*.o" "%TEMP%\py_res.o" -o ..\Dubhub.exe -lgdiplus -lgdi32 -ldwmapi -lole32 -loleaut32 -luuid -lstrmiids -lmfuuid -lcfgmgr32 -lsetupapi -lhid -ldxva2 -liphlpapi -lwinmm -lshell32 -lversion -lwinhttp -lbcrypt -lcomdlg32 || exit /b 1
if not exist ..\filtro mkdir ..\filtro
g++ -specs=endfile.specs -std=c++17 -O2 -s -static -shared -ffunction-sections -fdata-sections -Wl,--gc-sections apo\filtro.cpp voz.cpp "%TEMP%\dubhuv_rn\*.o" apo\filtro.def -o ..\filtro\DubhuvFiltro.dll -lole32 -luuid || exit /b 1
echo Listo: Dubhub.exe y filtro\DubhuvFiltro.dll
