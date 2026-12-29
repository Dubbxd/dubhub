# Añadir un dispositivo · Adding a device

**Español** · [English below](#english)

Dubhub tiene un motor pequeño y un archivo de texto por dispositivo. Al conectar un equipo, busca el archivo que se llama como su número USB y abre solo ese. Tener miles de archivos no hace el programa más pesado.

| Dónde | Para qué |
| --- | --- |
| `dispositivos/1038-2232.txt` | Perfiles de la comunidad. Llegan por pull request. |
| `mis-dispositivos/1038-2232.txt` | Los tuyos. No se suben a GitHub y ganan a los de la comunidad. |

En la app: **Ajustes → Tu equipo → Mis dispositivos** abre tu carpeta y escribe en `LEEME.txt` los números y canales de lo que tienes conectado. Después de guardar tu archivo, pulsa **Buscar aparatos**.

### Sin programar: comparte un informe

¿A tu equipo le faltan funciones? En **Ajustes → Tu equipo**, pulsa **Crear informe**. Dubhub guarda y copia un texto con los modelos y canales de lo que tienes conectado. Revísalo y pégalo en [Equipo nuevo](https://github.com/Dubbxd/dubhub/issues/new?template=device.yml), que es público. Dubhub no envía nada por su cuenta.

El informe no lleva números de serie ni el valor de tus ajustes. Dice a qué canales se puede hablar; las órdenes de cada función hay que buscarlas en una fuente o investigarlas con el equipo real.

## Cómo hablan los equipos

Casi todo se conecta por USB. Lo básico es estándar y Dubhub ya lo cubre con cualquier marca. Lo avanzado depende del fabricante.

| Equipo | Lo estándar | Qué permite | Lo propio de cada marca |
| --- | --- | --- | --- |
| Micrófonos y audífonos | USB Audio Class (UAC) y audio de Windows | Volumen, silencio, balance, calidad | Batería, cancelación de ruido, escucharte, luces |
| Botones de audífonos | HID, páginas Consumer (`0C`) y Telephony (`0B`) | Volumen, silencio y colgar, si el equipo los informa | — |
| Micrófonos XLR | Ninguno: son analógicos | Lo controla la interfaz de audio | Según la interfaz |
| Pantallas | DDC/CI con códigos MCCS | Brillo, contraste, color, entrada | Modos de juego |
| Mouse y teclados | HID, página Generic Desktop (`01`) | Moverse y escribir | DPI, sondeo, luces, activación |
| Luces | HID LampArray (Dynamic Lighting de Windows) | Color de cada luz, en los equipos compatibles | La mayoría usa además su propio protocolo |
| Cámaras | USB Video Class (UVC) | Exposición, enfoque, color | Seguimiento, efectos |

**El más común para funciones avanzadas es HID con un canal propio del fabricante.** Por eso el motor habla HID.

| Familia | Cómo es | En Dubhub |
| --- | --- | --- |
| Logitech HID++ 2.0 | El equipo dice qué funciones tiene | En el programa: un solo código sirve para muchos modelos |
| Wooting | Protocolo propio | En el programa: necesita leer la tecla en vivo |
| SteelSeries, HyperX y parecidos | Órdenes cortas y fijas | Con un perfil |
| Razer | Mensajes de 90 bytes con suma de control | Se puede con `metodo = feature` y `suma`; sin perfiles probados |

**El punto medio:** si las órdenes son fijas, va en un perfil. Solo entra código al programa cuando una familia entera necesita algo que un perfil no puede hacer.

### Silencio con el botón del equipo

Un equipo *puede* avisar a Windows cuando lo silencias, pero no está obligado. Cuando un micrófono de mesa no avisa, Dubhub lo nota porque deja de llegar señal. Lo comprueba mientras su ventana está abierta.

## El formato

```ini
# SteelSeries Arctis Nova 5
nombre = SteelSeries Arctis Nova 5
tipo = auriculares
forma = a_lado
canal = ffc0:0001
fuente = https://github.com/Sapd/HeadsetControl
probado = no

[Batería]
leer = 00 b0
valor = 4
valido = 0-100
unidad = %

[Escucharte a ti]
leer = 00 20
valor = 63
escribir = 00 39 {v}
guardar = 00 09
rango = 0-10
```

**Del equipo**

| Clave | Qué es |
| --- | --- |
| `nombre` | Como lo verá la gente. Si está en `src/catalogo.txt`, usa el mismo nombre |
| `tipo` | `raton`, `teclado`, `auriculares` o `microfono` |
| `canal` | Página y uso HID, en hexadecimal. Solo canales del fabricante |
| `fuente` | De dónde salen las órdenes. Obligatoria |
| `probado` | `si` solo cuando alguien lo comprobó con el equipo real. Con `no`, el perfil solo lee |
| `forma` | Imagen 3D, de la lista en `src/res.h` |
| `metodo` | `informe` (normal) o `feature` |
| `espera` | Milisegundos entre órdenes, de 0 a 200 |
| `suma` | Suma de control: `xor 2-87 88` |

**De cada función**

| Clave | Qué es |
| --- | --- |
| `leer` | Bytes que se envían para preguntar. El primero es el número de informe |
| `responde` | Cómo empieza la respuesta. Si falta, igual que `leer` |
| `valor` | Byte de la respuesta, contando desde 0. `6-7` une dos bytes, primero el alto |
| `valido` | Fuera de este rango se muestra «Sin leer» |
| `convierte` | Cambia la escala: `0-4 0-100` |
| `unidad` | Texto junto al número |
| `escribir` | Orden para cambiarlo. `{v}` es el valor; `{alto}` y `{bajo}`, sus dos bytes |
| `guardar` | Orden que se envía después. Se puede repetir |
| `rango` · `opciones` · `interruptor` | El control: `0-10 1` · `0 Bajo, 1 Alto` · `si` |
| `avanzado` | `si` lo pone en la pestaña Avanzado |

Si dos modelos son iguales, el segundo archivo lleva una sola línea: `igual = 1038-2232`.

## Seguridad

- Los perfiles son datos: no ejecutan código.
- El motor no abre los canales de teclas ni los de llaves de seguridad, y no envía valores fuera del rango declarado. Los archivos de `mis-dispositivos/` sí pueden escribir: usa solo los que entiendas.
- Una orden equivocada puede desconfigurar un equipo. No envíes órdenes adivinadas ni de actualización de firmware.

## Antes del pull request

1. Ejecuta `.\Dubhub.exe --perfiles resultado.txt`. GitHub hace la misma revisión.
2. Di qué modelo probaste y qué funciones. Si no lo tienes, deja `probado = no`.
3. Comprueba que la licencia de tu fuente sea compatible con GPL-3.0.

---

<a id="english"></a>
## English

Dubhub has a small engine and one text file per device. When you plug something in, it looks for the file named after its USB number (`vendor-product.txt`, lowercase hex) and opens only that one, so the number of supported devices does not make the program heavier.

- `dispositivos/` holds community profiles. `mis-dispositivos/` holds your own; they stay on your PC and take priority.
- In the app, **Ajustes → Tu equipo → Mis dispositivos** opens your folder and lists the USB numbers and HID channels of what you have connected.
- **No coding:** press **Ajustes → Tu equipo → Crear informe** to create a device report. Review it and paste it in a [New device](https://github.com/Dubbxd/dubhub/issues/new?template=device.yml) issue, which is public. Dubhub never sends anything by itself.
- Basic features use standards that work with any brand: USB Audio Class, DDC/CI (MCCS) for monitors, USB Video Class and HID. Advanced features usually travel over **vendor-defined HID**, which is what profiles describe.
- Keys: `nombre` name · `tipo` type (`raton` mouse, `teclado` keyboard, `auriculares` headset, `microfono` microphone) · `canal` HID page:usage · `fuente` source · `probado` tested · `leer` read request · `responde` reply prefix · `valor` byte in the reply (from 0, including the report ID) · `valido` valid range · `convierte` scale · `unidad` unit · `escribir` write request, with `{v}` as the value · `guardar` save request · `rango` range · `opciones` choices · `interruptor` switch · `avanzado` advanced · `igual` same as another file.
- Profiles with `probado = no` are read-only until someone confirms them on real hardware.
- Run `.\Dubhub.exe --perfiles result.txt` before opening a pull request. Never submit guessed or firmware-update commands.

## Fuentes · Sources

- [USB HID Usage Tables](https://www.usb.org/sites/default/files/documents/hut1_12v2.pdf)
- [Windows USB Audio 2.0](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/usb-2-0-audio-drivers) · [Dynamic Lighting](https://learn.microsoft.com/en-us/windows-hardware/design/component-guidelines/dynamic-lighting-devices)
- [Logitech HID++ (Solaar)](https://github.com/pwr-Solaar/Solaar/blob/master/docs/features.md) · [HeadsetControl](https://github.com/Sapd/HeadsetControl) · [OpenRazer](https://github.com/openrazer/openrazer) · [libratbag](https://github.com/libratbag/libratbag)
