#!/bin/sh
# Escribe los archivos de winget para la versión publicada en version.txt. Uso: sh instalador/winget.sh
# Antes descarga el instalador publicado y comprueba que sea el firmado
set -e
dato() { sed -n "s/^$1=//p" version.txt | tr -d '\r'; }
v=$(dato version | sed "s/^\([0-9]*\.[0-9]*\.[0-9]*\)\.0$/\1/"); tag=$(dato etiqueta); sha=$(dato sha256); esquema=1.28.0
web=https://github.com/Dubbxd/dubhub; url="$web/releases/download/$tag/Dubhub-Instalar.exe"; d="winget/manifests/d/Dubbxd/Dubhub/$v"
[ -n "$v" ] && [ -n "$tag" ] && [ ${#sha} -eq 64 ] || { echo "version.txt está incompleto"; exit 1; }
t=$(mktemp); trap 'rm -f "$t"' EXIT; curl -fsSL -o "$t" "$url"
[ "$(openssl dgst -sha256 -r "$t" | cut -c1-64)" = "$sha" ] || { echo "El instalador publicado no coincide con version.txt"; exit 1; }
mkdir -p "$d"
cab() { printf '# yaml-language-server: $schema=https://aka.ms/winget-manifest.%s.%s.schema.json\n\nPackageIdentifier: Dubbxd.Dubhub\nPackageVersion: %s\n' "$1" "$esquema" "$v"; }
fin() { printf 'ManifestType: %s\nManifestVersion: %s\n' "$1" "$esquema"; }
{ cab version; echo 'DefaultLocale: en-US'; fin version; } > "$d/Dubbxd.Dubhub.yaml"
{ cab installer; cat <<Y
InstallerLocale: es-MX
Platform:
- Windows.Desktop
MinimumOSVersion: 10.0.0.0
InstallerType: nullsoft
Scope: user
InstallModes:
- interactive
- silent
- silentWithProgress
UpgradeBehavior: install
ProductCode: Dubhub
Installers:
- Architecture: x64
  InstallerUrl: $url
  InstallerSha256: $(echo "$sha" | tr a-f A-F)
Y
fin installer; } > "$d/Dubbxd.Dubhub.installer.yaml"
{ cab defaultLocale; cat <<Y
PackageLocale: en-US
Publisher: Dubhub
PublisherUrl: https://github.com/Dubbxd
PublisherSupportUrl: $web/issues
PrivacyUrl: $web/blob/main/PRIVACIDAD.md
Author: Dubbxd
PackageName: Dubhub
PackageUrl: $web
License: GPL-3.0-only
LicenseUrl: $web/blob/main/LICENSE
ShortDescription: Lightweight open source app to adjust your microphone, headset, camera, monitor, mouse and keyboard from one place.
Description: |-
  Dubhub is a small native Windows tray app that finds your microphone, headset, camera, monitor, mouse, keyboard and lights, and lets you adjust them from one place. Available features depend on each model. The interface is in Spanish for now. This is a beta.
  An optional voice filter, off by default, lets other apps hear your processed voice. It asks for administrator permission and turns off Windows protected audio while it is enabled.
  Dubhub is independent and not endorsed by any hardware brand.
Tags:
- audio
- headset
- keyboard
- microphone
- monitor
- mouse
- open-source
- peripherals
- rgb
- webcam
ReleaseNotesUrl: $web/releases/tag/$tag
Y
fin defaultLocale; } > "$d/Dubbxd.Dubhub.locale.en-US.yaml"
{ cab locale; cat <<Y
PackageLocale: es-MX
Publisher: Dubhub
PackageName: Dubhub
License: GPL-3.0-only
ShortDescription: App ligera y de código abierto para ajustar tu micrófono, audífonos, cámara, monitor, ratón y teclado desde un solo lugar.
Description: |-
  Dubhub es una app pequeña y nativa para Windows que vive junto al reloj. Detecta tu micrófono, audífonos, cámara, monitor, ratón, teclado y luces, y te deja ajustarlos desde un solo lugar. Las funciones dependen de cada modelo. Es una beta.
  El filtro de voz es opcional y viene apagado. Permite que otras apps reciban tu voz procesada, pide permiso de administrador y desactiva la protección de audio de Windows mientras está activo.
  Dubhub es independiente y ninguna marca lo respalda.
ReleaseNotesUrl: $web/releases/tag/$tag
Y
fin locale; } > "$d/Dubbxd.Dubhub.locale.es-MX.yaml"
echo "Listo: $d"
