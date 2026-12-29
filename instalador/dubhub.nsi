; SPDX-License-Identifier: GPL-3.0-only
; Instalador de Dubhub para NSIS 3. Primero compilar.cmd, luego instalador.cmd.
; Se instala solo para tu usuario y no pide permiso de administrador.
Unicode true
!include MUI2.nsh
!include LogicLib.nsh
!include WinVer.nsh
!include x64.nsh
!include FileFunc.nsh

!getdllversion "..\Dubhub.exe" V
!define VERSION "${V1}.${V2}.${V3}"
!ifndef NOMBRE
!define NOMBRE "Dubhub"                        ; las pruebas usan otro para no tocar una instalacion real
!endif
!define QUITAR "Software\Microsoft\Windows\CurrentVersion\Uninstall\${NOMBRE}"
!define INICIO "Software\Microsoft\Windows\CurrentVersion\Run"
!ifndef FILTRO
!define FILTRO "SOFTWARE\Dubhuv"              ; la app lo crea al activar el filtro de voz o el ecualizador. Las pruebas usan otra clave
!endif

!ifndef APP
!define APP "..\Dubhub.exe"                  ; las pruebas instalan un programa de mentira
!endif
!ifndef VENTANA
!define VENTANA "Dubhuv"                       ; clase de la ventana de la app
!endif

Name "Dubhub"
!ifndef SALIDA
!define SALIDA "..\Dubhub-Instalar.exe"
!endif
OutFile "${SALIDA}"
InstallDir "$LOCALAPPDATA\Programs\Dubhub"
InstallDirRegKey HKCU "${QUITAR}" "InstallLocation"
RequestExecutionLevel user
SetCompressor /SOLID lzma
ManifestDPIAware true
BrandingText " "
VIProductVersion "${V1}.${V2}.${V3}.${V4}"
VIAddVersionKey ProductName "Dubhub"
VIAddVersionKey FileDescription "Instalador de Dubhub"
VIAddVersionKey FileVersion "${VERSION}"
VIAddVersionKey LegalCopyright "GPL-3.0"

!define MUI_ICON "..\src\res\dubhuv.ico"
!define MUI_UNICON "..\src\res\dubhuv.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP "lado.bmp"
!define MUI_WELCOMEPAGE_TITLE "$(HOLA)"
!define MUI_WELCOMEPAGE_TEXT "$(QUEHACE)"
!define MUI_FINISHPAGE_TITLE "$(LISTO)"
!define MUI_FINISHPAGE_TEXT "$(DONDE)"
!define MUI_FINISHPAGE_RUN "$INSTDIR\Dubhub.exe"
!define MUI_FINISHPAGE_RUN_TEXT "$(ABRIR)"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "Spanish"

LangString HOLA ${LANG_SPANISH} "Todo tu setup. Un solo hub."
LangString HOLA ${LANG_ENGLISH} "Your whole setup. One hub."
LangString QUEHACE ${LANG_SPANISH} "Dubhub ajusta tu micrófono, audífonos, cámara, monitor, mouse y teclado desde un solo lugar.$\r$\n$\r$\nSe instala solo para tu usuario y no necesita permiso de administrador. Si ya lo tenías instalado aquí, se actualiza y conserva tus ajustes.$\r$\n$\r$\nBusca versiones nuevas una vez al día y se actualiza sola. Puedes apagarlo en Ajustes.$\r$\n$\r$\nEs gratis y de código abierto (GPL-3.0), sin ninguna garantía."
LangString QUEHACE ${LANG_ENGLISH} "Dubhub controls your microphone, headset, camera, monitor, mouse and keyboard from one place. The app is in Spanish for now.$\r$\n$\r$\nIt installs for your user only and does not need administrator permission. If it was already installed here, it is updated and your settings are kept.$\r$\n$\r$\nIt looks for new versions once a day and updates itself. You can turn this off in Ajustes (Settings).$\r$\n$\r$\nFree and open source (GPL-3.0), with no warranty."
LangString LISTO ${LANG_SPANISH} "Dubhub está listo"
LangString LISTO ${LANG_ENGLISH} "Dubhub is ready"
LangString DONDE ${LANG_SPANISH} "Lo encuentras en el menú Inicio. Al cerrar la ventana sigue junto al reloj."
LangString DONDE ${LANG_ENGLISH} "Find it in the Start menu. When you close its window it stays next to the clock."
LangString ABRIR ${LANG_SPANISH} "Abrir Dubhub"
LangString ABRIR ${LANG_ENGLISH} "Open Dubhub"
LangString VIEJO ${LANG_SPANISH} "Dubhub necesita Windows 10 u 11 de 64 bits."
LangString VIEJO ${LANG_ENGLISH} "Dubhub needs 64-bit Windows 10 or 11."
LangString ABIERTO ${LANG_SPANISH} "No pude cerrar Dubhub. Ciérralo desde Ajustes, Salir, y vuelve a intentarlo."
LangString ABIERTO ${LANG_ENGLISH} "Dubhub could not be closed. Quit it from Ajustes (Settings), Salir (Quit), and try again."
LangString AJUSTES ${LANG_SPANISH} "¿Quieres borrar también tus ajustes, tus dispositivos y la copia de tu teclado?"
LangString AJUSTES ${LANG_ENGLISH} "Do you also want to delete your settings, your devices and your keyboard backup?"
LangString CONFILTRO ${LANG_SPANISH} "El filtro de voz o el ecualizador está instalado en Windows. Hay que quitarlo antes para devolver la protección de audio. Windows te pedirá permiso y el sonido se cortará un momento."
LangString CONFILTRO ${LANG_ENGLISH} "The voice filter or the equalizer is installed in Windows. It must be removed first to restore the audio protection. Windows will ask for permission and sound will stop for a moment."
LangString SIGUE ${LANG_SPANISH} "El filtro de voz o el ecualizador sigue instalado, así que no quité Dubhub. Vuelve a intentarlo y acepta el permiso."
LangString SIGUE ${LANG_ENGLISH} "The voice filter or the equalizer is still installed, so Dubhub was not removed. Try again and accept the permission."

; Cierra Dubhub solo si es la copia de esta carpeta la que esta abierta. Al cerrar guarda sus ajustes
!macro CERRAR un
Function ${un}cerrar
  StrCpy $1 0
  ${Do}
    ${IfNot} ${FileExists} "$INSTDIR\Dubhub.exe"
      Return
    ${EndIf}
    ClearErrors
    FileOpen $0 "$INSTDIR\Dubhub.exe" a
    ${IfNot} ${Errors}
      FileClose $0
      Return
    ${EndIf}
    ${If} $1 = 0
      FindWindow $0 "${VENTANA}"
      ${If} $0 <> 0
        SendMessage $0 0x16 1 0 /TIMEOUT=6000  ; WM_ENDSESSION: la salida ordenada de la app
      ${EndIf}
    ${EndIf}
    IntOp $1 $1 + 1
    Sleep 250
  ${LoopUntil} $1 > 40
  MessageBox MB_OK|MB_ICONEXCLAMATION "$(ABIERTO)" /SD IDOK
  SetErrorLevel 2
  Abort "$(ABIERTO)"
FunctionEnd
!macroend
!insertmacro CERRAR ""
!insertmacro CERRAR "un."

Function .onInit
  ${IfNot} ${RunningX64}
  ${OrIfNot} ${AtLeastWin10}
    MessageBox MB_OK|MB_ICONSTOP "$(VIEJO)" /SD IDOK
    SetErrorLevel 3
    Abort
  ${EndIf}
FunctionEnd

; Al actualizarse sola, la app pide volver a abrirse como estaba
Function reabrir
  ${GetParameters} $0
  ClearErrors
  ${GetOptions} $0 "/ABRIR=" $1
  ${If} ${Errors}
    Return
  ${EndIf}
  ${If} $1 == "ventana"
    Exec '"$INSTDIR\Dubhub.exe"'
  ${Else}
    Exec '"$INSTDIR\Dubhub.exe" --tray'
  ${EndIf}
FunctionEnd

Section
  Call cerrar
  SetOutPath "$INSTDIR\filtro"
  File "..\filtro\DubhuvFiltro.dll"
  Delete "$INSTDIR\dispositivos\*.txt"         ; los de la comunidad se renuevan. mis-dispositivos no se toca
  SetOutPath "$INSTDIR\dispositivos"
  File "..\dispositivos\*.txt"
  SetOutPath "$INSTDIR\licencias"
  File "..\LICENSE"
  File "..\THIRD-PARTY.md"
  File /oname=RNNoise.txt "..\src\rnnoise\COPYING"
  File /oname=Figtree.txt "..\src\res\OFL.txt"
  SetOutPath "$INSTDIR"
  File /oname=Dubhub.exe "${APP}"
  WriteUninstaller "$INSTDIR\Desinstalar.exe"
  CreateShortcut "$SMPROGRAMS\${NOMBRE}.lnk" "$INSTDIR\Dubhub.exe"
  WriteRegStr HKCU "${QUITAR}" "DisplayName" "Dubhub"
  WriteRegStr HKCU "${QUITAR}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${QUITAR}" "DisplayIcon" "$INSTDIR\Dubhub.exe"
  WriteRegStr HKCU "${QUITAR}" "Publisher" "Dubhub"
  WriteRegStr HKCU "${QUITAR}" "URLInfoAbout" "https://github.com/Dubbxd/dubhub"
  WriteRegStr HKCU "${QUITAR}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${QUITAR}" "UninstallString" '"$INSTDIR\Desinstalar.exe"'
  WriteRegStr HKCU "${QUITAR}" "QuietUninstallString" '"$INSTDIR\Desinstalar.exe" /S'
  WriteRegDWORD HKCU "${QUITAR}" "NoModify" 1
  WriteRegDWORD HKCU "${QUITAR}" "NoRepair" 1
  SectionGetSize 0 $0
  WriteRegDWORD HKCU "${QUITAR}" "EstimatedSize" $0
  Call reabrir
SectionEnd

Section "Uninstall"
  SetRegView 64
  ClearErrors
  ReadRegDWORD $0 HKLM "${FILTRO}" "ProteccionPuesta"
  ${IfNot} ${Errors}
    MessageBox MB_OKCANCEL|MB_ICONINFORMATION "$(CONFILTRO)" /SD IDCANCEL IDOK sigue
    SetErrorLevel 4
    Abort "$(SIGUE)"
    sigue:
    Call un.cerrar
    ExecShellWait "runas" "$INSTDIR\Dubhub.exe" '--filtro quitar "-"'
    ClearErrors
    ReadRegDWORD $0 HKLM "${FILTRO}" "ProteccionPuesta"
    ${IfNot} ${Errors}
      MessageBox MB_OK|MB_ICONEXCLAMATION "$(SIGUE)" /SD IDOK
      SetErrorLevel 4
      Abort "$(SIGUE)"
    ${EndIf}
  ${EndIf}
  Call un.cerrar
  ReadRegStr $0 HKCU "${INICIO}" "Dubhub"      ; solo si arranca esta copia
  ${If} $0 == '"$INSTDIR\Dubhub.exe" --tray'
    DeleteRegValue HKCU "${INICIO}" "Dubhub"
  ${EndIf}
  Delete "$SMPROGRAMS\${NOMBRE}.lnk"
  Delete "$INSTDIR\Dubhub.exe"
  Delete "$INSTDIR\filtro\DubhuvFiltro.dll"
  RMDir "$INSTDIR\filtro"
  Delete "$INSTDIR\dispositivos\*.txt"
  RMDir "$INSTDIR\dispositivos"
  Delete "$INSTDIR\licencias\LICENSE"
  Delete "$INSTDIR\licencias\THIRD-PARTY.md"
  Delete "$INSTDIR\licencias\RNNoise.txt"
  Delete "$INSTDIR\licencias\Figtree.txt"
  RMDir "$INSTDIR\licencias"
  MessageBox MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2 "$(AJUSTES)" /SD IDNO IDNO conserva
  Delete "$INSTDIR\config.txt"
  Delete "$INSTDIR\teclado-original.txt"
  Delete "$INSTDIR\mis-imagenes\descargadas\*.png"
  Delete "$INSTDIR\mis-imagenes\descargadas\*.txt"
  Delete "$INSTDIR\mis-imagenes\descargadas\*.quitada"
  RMDir "$INSTDIR\mis-imagenes\descargadas"
  Delete "$INSTDIR\mis-imagenes\*.png"
  RMDir "$INSTDIR\mis-imagenes"
  Delete "$INSTDIR\mis-dispositivos\*.txt"
  RMDir "$INSTDIR\mis-dispositivos"
  conserva:
  Delete "$INSTDIR\Desinstalar.exe"
  RMDir "$INSTDIR"                             ; solo se borra si quedo vacia
  DeleteRegKey HKCU "${QUITAR}"
SectionEnd
