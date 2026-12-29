# Contributing · Cómo colaborar

## English

1. **Open an issue first** for anything bigger than a small fix, so nobody works twice.
2. Fork the repository and create a branch.
3. Make one change per pull request.
4. Run `compilar.cmd` and `probar.cmd`. Both must finish without errors.
5. Open the pull request and fill in the template. GitHub builds and tests it automatically.
6. A maintainer reviews it. Nothing is merged without approval.

**If your change talks to a device**, say which exact model you tested, what you changed and how to undo it. Never send a command you have not confirmed on the real device or in a cited source. Changes to the voice filter or its installer get extra review.

**Not accepted:** product photos or logos of other brands, drivers or programs from other companies, code whose license is not compatible with GPL-3.0, telemetry, or files with personal data.

**New device features** are text files in `dispositivos/`, no compiler needed. Read [docs/DISPOSITIVOS.md](docs/DISPOSITIVOS.md#english).

**New device names** go in `src/catalogo.txt`; the first lines explain the format. To use your own photo locally, open the device in Dubhub and press the camera button next to its name. Do not include it in the pull request.

**Device images** are our own 3D models: the shapes are in `arte/modelos.js` and `arte/dibujos.py` renders them. Run `python arte/dibujos.py raton --rapido` for a quick preview. [See them all](docs/modelos.jpg). The last field of each line in `src/catalogo.txt` says which shape a device uses.

By contributing you agree that your work is released under GPL-3.0.

## Español

1. **Abre primero un issue** si no es un arreglo pequeño, para que nadie trabaje dos veces.
2. Haz un fork y crea una rama.
3. Un solo cambio por pull request.
4. Ejecuta `compilar.cmd` y `probar.cmd`. Los dos deben terminar sin errores.
5. Abre el pull request y completa la plantilla. GitHub lo compila y prueba automáticamente.
6. Una persona encargada lo revisa. Nada se integra sin aprobación.

**Si tu cambio habla con un aparato**, indica el modelo exacto en que lo probaste, qué cambiaste y cómo deshacerlo. No envíes órdenes que no hayas comprobado en el aparato real o en una fuente citada. Los cambios en el filtro de voz o su instalador se revisan con más cuidado.

**No se aceptan:** fotos de productos o logos de otras marcas, controladores o programas de otras empresas, código con licencia incompatible con GPL-3.0, telemetría ni archivos con datos personales.

**Las funciones de equipos nuevos** son archivos de texto en `dispositivos/`, sin compilar. Lee [docs/DISPOSITIVOS.md](docs/DISPOSITIVOS.md).

**Los nombres de equipos nuevos** van en `src/catalogo.txt`; las primeras líneas explican el formato. Para usar una foto tuya, abre el equipo en Dubhub y pulsa la cámara junto a su nombre. No la incluyas en el pull request.

**Las imágenes de los aparatos** son modelos 3D propios: las formas están en `arte/modelos.js` y `arte/dibujos.py` las renderiza. Usa `python arte/dibujos.py raton --rapido` para una vista rápida. [Míralos todos](docs/modelos.jpg). El último campo de cada línea de `src/catalogo.txt` dice qué forma usa cada equipo.

Al colaborar aceptas que tu trabajo se publique con GPL-3.0.

## Map · Mapa

| File · Archivo | |
|---|---|
| `src/main.cpp` | Interface · Interfaz |
| `src/devices.cpp`, `src/teclado.cpp`, `src/camara.cpp` | Devices · Aparatos |
| `src/audio.cpp`, `src/voz.cpp`, `src/apps.cpp`, `src/silencio.cpp` | Audio |
| `src/apo/`, `src/instalar.cpp` | Voice filter and installer · Filtro de voz e instalador |
| `instalador/`, `instalador.cmd` | Installer, needs NSIS 3 · Instalador, necesita NSIS 3 |
| `src/pruebas/` | Tests · Pruebas |

The project was first called *Dubhuv*; some internal names keep it so existing installations keep working. · El proyecto se llamó primero *Dubhuv*; algunos nombres internos lo conservan para no romper instalaciones.
