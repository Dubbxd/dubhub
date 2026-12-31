# Edición de Microsoft Store

[English below](#microsoft-store-edition)

**Ya está publicada: [Dubhub en Microsoft Store](https://apps.microsoft.com/detail/9PNQ34C44TGX).** Para tener todas las funciones, usa la versión de [GitHub](https://github.com/Dubbxd/dubhub/releases).

La Store firma Dubhub y lo actualiza, así que no aparece el aviso de descarga poco habitual. El código es el mismo que el de la versión de GitHub.

| | GitHub | Microsoft Store |
| --- | --- | --- |
| Micrófono, audífonos, cámara, monitor, ratón, teclado, luces, botones, modos y colores | Sí | Sí |
| Mejorar mi voz en todas las apps (Discord, OBS) | Sí | No |
| Voz mejorada en «Escucharme», en la prueba y con un cable virtual | Sí | Sí |
| Elegir el micrófono o la salida principal | Dentro de Dubhub | Dubhub abre Sonido de Windows |
| Actualizaciones | Dubhub, una vez al día | Microsoft Store. Dubhub solo pregunta si hay una y avisa |
| Ajustes | Junto al programa | En la carpeta de datos de la app. La primera vez se copian los de la versión instalada |

El filtro de voz queda fuera porque pide permiso de administrador y trabaja dentro del audio de Windows. [Microsoft no admite ninguna de las dos cosas](https://learn.microsoft.com/en-us/windows/msix/desktop/desktop-to-uwp-prepare) en un paquete de la Store. Si ya lo activaste con la versión de GitHub, sigue funcionando y se quita desde ella.

El aparato principal se elige en Windows porque la Store [solo admite cambiar sus ajustes por vías documentadas](https://learn.microsoft.com/en-us/windows/apps/publish/store-policies) (regla 10.2.8), y para eso no hay ninguna.

## Crear el paquete

```
compilar.cmd
powershell -ExecutionPolicy Bypass -File instalador\tienda.ps1
```

Sale `Dubhub-Tienda.msix`. No necesita el SDK de Windows. Sin más datos es un paquete solo para probar, y en Windows 11 se instala desde PowerShell como administrador:

```
Add-AppxPackage -Path .\Dubhub-Tienda.msix -AllowUnsigned
```

Para publicarlo, usa los tres datos de **Identidad del producto** en Partner Center: `-Nombre`, `-Editor` y `-Autor`.

## Publicar

1. Crea la cuenta de desarrollador individual en [storedeveloper.microsoft.com](https://storedeveloper.microsoft.com). Pide una identificación oficial y una selfie.
2. Reserva el nombre. Si «Dubhub» está ocupado, cambia también `DisplayName` en `instalador/tienda.xml`.
3. Crea el paquete con la identidad que te dieron y súbelo. Para probar con pocas personas, elige **Audiencia privada** en la primera publicación: después de hacerla pública ya no se puede.
4. Explica `runFullTrust`: es una app de escritorio que habla por USB con los equipos de la persona.
5. Indica la política de datos: [PRIVACIDAD.md](../PRIVACIDAD.md).
6. En la descripción, di que las funciones dependen del modelo y que Dubhub no está afiliado a ninguna marca. No uses marcas como palabras clave.

La Store reserva el cuarto número de la versión: la 1.14.2 se sube como 1.14.2000.0, y cada envío debe llevar un número mayor que el anterior.

## Microsoft Store edition

**Available now: [Dubhub in Microsoft Store](https://apps.microsoft.com/detail/9PNQ34C44TGX).** Same code as the GitHub version. The Store signs and updates it. The system-wide voice filter is left out, because Store packages cannot ask for administrator permission or load code into Windows audio. The default microphone and output are chosen in Windows Sound settings, because the Store only allows documented ways to change them. On first run it copies the settings of the installed version. Build it with `compilar.cmd` and then `instalador\tienda.ps1`, passing `-Nombre`, `-Editor` and `-Autor` from Partner Center to publish it.
