# Dubhub en winget

[English below](#dubhub-on-winget)

winget viene con Windows 11 y con las versiones recientes de Windows 10. Usa el mismo instalador que GitHub, así que **incluye todas las funciones**, también el filtro de voz.

Cuando Microsoft acepte el paquete, se instalará así:

```
winget install Dubbxd.Dubhub
```

Hasta entonces, usa el instalador de [Releases](https://github.com/Dubbxd/dubhub/releases).

## Preparar una versión

Hazlo después de publicar la versión y su `version.txt` firmado:

```
sh instalador/winget.sh
winget validate --manifest winget\manifests\d\Dubbxd\Dubhub\1.0.0.10
```

El guion descarga el instalador publicado y se detiene si no coincide con `version.txt`. Los archivos salen en `winget/`, que no se sube a este repositorio. Si `validate` dice que no encuentra la ruta, copia la carpeta a una más corta: winget no admite rutas muy largas.

## Probarlo en tu PC

Desde una terminal como administrador, activa los archivos locales. Desactívalos al terminar:

```
winget settings --enable LocalManifestFiles
winget install --manifest <carpeta>
winget settings --disable LocalManifestFiles
```

## Enviarlo

1. Haz un fork de [microsoft/winget-pkgs](https://github.com/microsoft/winget-pkgs) y copia ahí la carpeta de la versión, con la misma ruta.
2. Abre un pull request con el título `New package: Dubbxd.Dubhub version 1.0.0.10`. En las siguientes, `Update: Dubbxd.Dubhub to X`.
3. La primera vez, un bot pide firmar el acuerdo de colaboración de Microsoft (CLA). Lo firma quien envía.
4. Microsoft analiza el instalador y una persona puede revisarlo. Si un antivirus lo marca, no entra hasta aclararlo.

No borres ni cambies un instalador ya publicado: winget comprueba su huella. Dubhub también se actualiza solo, así que no hace falta enviar cada beta.

## Dubhub on winget

winget uses the same installer as GitHub, so every feature is included. Once Microsoft accepts the package: `winget install Dubbxd.Dubhub`. To prepare a version, publish it with its signed `version.txt`, run `sh instalador/winget.sh`, validate the output with `winget validate`, and open a pull request in [microsoft/winget-pkgs](https://github.com/microsoft/winget-pkgs). Never replace a published installer: winget checks its hash.
