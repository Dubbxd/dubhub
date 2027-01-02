# Añadir un dispositivo · Adding a device

**Español** · [English below](#english)

Dubhub tiene un motor pequeño y un archivo de texto por dispositivo. Al conectar un equipo, busca el archivo que se llama como su número USB y abre solo ese. Tener miles de archivos no hace el programa más pesado.

| Dónde | Para qué |
| --- | --- |
| `dispositivos/1038-2232.txt` | Perfiles de la comunidad. Llegan por pull request. |
| `mis-dispositivos/1038-2232.txt` | Los tuyos. No se suben a GitHub y ganan a los de la comunidad. |

En la app: **Ajustes → Tu equipo → Mis dispositivos** abre tu carpeta y escribe en `LEEME.txt` los números y canales de lo que tienes conectado. Después de guardar tu archivo, pulsa **Buscar aparatos**.

### Sin programar: envía tus equipos

¿A tu equipo le faltan funciones? En **Ajustes → Tu equipo**, pulsa **Enviar mis equipos** y cuéntanos qué te gustaría ajustar. **Ver qué lleva** te enseña los modelos y canales antes de enviarlos. Dubhub no envía nada por su cuenta.

¿Prefieres publicarlo? Pulsa **Guardar una copia en mi PC**, revísala y pégala en [Equipo nuevo](https://github.com/Dubbxd/dubhub/issues/new?template=device.yml), que es público.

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

### Las tres capas

1. **Estándar.** Funciona con cualquier marca desde la primera descarga: volumen, silencio, imagen de la cámara, brillo del monitor, puntero y escritura.
2. **Familia.** Un protocolo que comparten muchos modelos. Va en el programa: Logitech HID++, Razer, ratones ASUS, teclados VIA y luces LampArray.
3. **Modelo.** Órdenes cortas y fijas. Van en un perfil de texto, sin tocar el programa.

Cada función avanzada aparece solo si el equipo dice que la tiene, o si una fuente abierta la documenta para ese número USB exacto. Una marca no se da por compatible entera: abajo está lo que cubre cada una.

Los equipos más usados, qué protocolo habla cada uno y qué conviene añadir después están en [PROTOCOLOS.md](PROTOCOLOS.md).

### Qué significa cada estado

| Estado | Qué quiere decir |
| --- | --- |
| Probado | Alguien lo comprobó con el equipo real en Dubhub |
| Documentado | Un proyecto abierto y maduro publica las órdenes para ese modelo exacto. Dubhub las usa, avisa en la ficha y falta comprobarlas |
| Básico | Solo lo estándar |

## Perfil de cada marca

Cada marca tiene su propia plataforma y su propio protocolo; no comparten uno. HyperX, por ejemplo, es de HP y usa NGENUITY, no el programa de Logitech. Si dejas abierto el programa del fabricante, puede volver a cambiar lo que ajustes en Dubhub.

### Logitech y ASTRO · G HUB, Options+

- **Cómo habla:** HID++ 2.0, un protocolo en el que el propio equipo dice qué funciones tiene. Por eso un solo código sirve para muchos modelos.
- **Ratones:** DPI, tasa de sondeo, batería, rueda libre o con pasos, y luces.
- **Teclados:** brillo y luces de color, batería, y F1 a F12 como teclas especiales.
- **Audífonos:** batería, escucharte a ti, apagado automático y luces.
- **Receptores compartidos** (Unifying, Bolt y parecidos): muestra cada aparato emparejado.
- **Audífonos nuevos** (G Pro X 2, G Pro X 3, G522, G325 y ASTRO A20 X): hablan Centurion, el sucesor de HID++, donde el receptor hace de puente. Batería en todos y, según el modelo, escucharte a ti, apagado automático, ecualizador, avisos y luces.
- **ASTRO A50** (Gen 4 y Gen 5): batería y si están cargando. El Gen 4 necesita la base en modo PC.
- **ASTRO A30:** protocolo aparte, con batería (la envían los audífonos al encenderse y cuando baja), ecualizador, mezcla de juego y chat, y puerta de ruido.
- **Estado:** probado en el G Pro X Superlight 2; el resto, documentado. Las luces se manejan con las funciones `0x8070` y `0x8071`; esta última, que se espera en el G705 y otros modelos recientes, solo se ha probado con un ratón simulado. Si el aparato dice tener dos o más zonas, o luces que se pintan una a una (`0x8081`), Dubhub ofrece combinar dos o tres colores; con una sola luz no lo ofrece. El informe anota las zonas, los efectos y las luces que dice tener cada Logitech. Tras cambiar la luz, Dubhub le devuelve al aparato el apagado en reposo. No cubre los modelos anteriores a HID++ 2.0.

### Razer · Synapse

- **Cómo habla:** mensajes de 90 bytes con suma de control. Cada modelo usa un identificador distinto, así que Dubhub lleva una tabla de 195 modelos exactos, [`src/razer.txt`](../src/razer.txt), generada desde OpenRazer.
- **Ratones:** DPI, tasa de sondeo, batería, brillo, efecto y color, según el modelo.
- **Teclados:** brillo, efecto y color; tasa de sondeo y batería donde existe.
- **Audífonos BlackShark V3, V3 Pro y V2 HyperSpeed:** batería, sonido, escucharte a ti, silencio del micrófono y apagado automático; en el V3 Pro, también cancelación de ruido y mezcla de juego y chat. Preguntarles muy seguido les corta la conexión, así que Dubhub pide cada dato una vez y luego escucha sus avisos.
- **Micrófonos, cámaras y los demás audífonos:** lo básico.
- **Estado:** documentado.

### SteelSeries · GG

- **Cómo habla:** órdenes cortas y fijas, distintas en cada generación. Van en perfiles.
- **Audífonos Arctis** (1 Wireless, 7, 7+, 9, Pro, GameBuds, Nova 3, 3P, 5, 7, Pro Wireless y Pro Omni): batería, escucharte a ti, volumen del micrófono, apagado automático y luces, según el modelo.
- **Ratones** (Aerox, Rival 3, 5, 310 y 600, Sensei 310 y Prime): DPI, tasa de sondeo, batería y color, según el modelo.
- **Teclados Apex:** lo básico.
- **Límite:** casi nunca dicen cómo están. Dubhub no marca nada hasta que eliges y luego recuerda tu elección. Al cambiar los DPI queda un solo nivel guardado en el ratón.
- **Estado:** documentado.

### HyperX · NGENUITY

- **Cómo habla:** cada producto usa órdenes distintas, y varían entre los fabricados por Kingston y por HP.
- **Audífonos:** Cloud II Wireless (batería y apagado automático), Cloud Alpha Wireless (también escucharte a ti y avisos de voz), Cloud III con cable (escucharte a ti) y Cloud III S, Cloud Alpha 2 Wireless y Cloud Flight (batería).
- **Micrófonos:** luces del QuadCast S y del DuoCast.
- **Ratones:** lo básico. La luz del Pulsefire Haste no se toca: al cambiarla, el ratón deja de usar su propio DPI.
- **Teclados:** lo básico.
- **Estado:** documentado.

### Corsair · iCUE

- **Cómo habla:** los audífonos Void y HS70 responden a una orden corta. Los ratones, los teclados y los audífonos nuevos usan otros protocolos, que Dubhub todavía no habla.
- **Audífonos:** batería en Void, Void Wireless V2, HS70, HS80 Max, Virtuoso XT, SE y Max; luces en HS70.
- **Ratones y teclados:** lo básico.
- **Estado:** documentado.

### Audeze y Sony

- **Audeze Maxwell y Maxwell 2:** solo batería; no dicen si están cargando.
- **Sony INZONE H5, H9 II y Buds, y PULSE 3D:** solo batería. Los Buds y los PULSE 3D la avisan cuando cambia; Dubhub no puede pedírsela.
- **Estado:** documentado, sin probar en equipos reales.

### ASUS ROG y TUF · Armoury Crate

- **Ratones** (24 números USB de Gladius, Keris, Chakram, Strix, Pugio y parecidos): DPI y tasa de sondeo.
- **Audífonos:** ROG Cetra SpeedNova completo.
- **Placas base:** luces AURA y tiras ARGB.
- **Teclados:** lo básico.
- **Estado:** Cetra probado; ratones y luces de placas, documentados.

### Wooting, Akko, Keychron y otros teclados

- **Wooting:** activación, Rapid Trigger y luces, con su propio protocolo. Probado en el Two HE.
- **Akko y MonsGeek** con receptor de 2.4 GHz: batería, luces y nombre exacto del modelo. El 5098B tiene además su foto en siete colores.
- **Akko 5098B** con cable (3151:4015): pone en hora la pantalla y le envía una imagen propia a uno de sus cinco espacios. Más de cien teclados comparten ese número, así que Dubhub pregunta primero el modelo (0x8F) y solo sigue si es el 1923 o el 2254. Las órdenes (0x28 para la hora, 0xA5 y 0x25 para la imagen de 172 × 320) son las mismas que usa el controlador web de Akko para este modelo; todavía no se han probado con un 5098B real. La imagen anterior de ese espacio se pierde: el teclado no permite leerla. Dubhub nunca borra la memoria completa. También por cable, el 1923 admite un color por tecla (0x0C, siete mensajes, y luego el efecto 13) y sus luces laterales (0x08). Guarda un solo diseño que no se puede leer, así que Dubhub recuerda el suyo, avisa antes de reemplazarlo y espera entre envíos: si se le manda muy seguido, el teclado deja de contestar hasta reconectarlo. El 2254 es la versión alemana, con otra distribución, y por eso no tiene dibujo de teclas.
- **EVision** (varios Redragon, como el K580, y otros que Windows llama «RGB Keyboard»): efecto, color, brillo, velocidad y arcoíris. Seis números 320F. Dubhub primero lee los 8 bytes de las luces (orden 05); si no contesta como se espera, no escribe nada. Después de cada cambio vuelve a leerlos. Las teclas, que están en la misma memoria, no se tocan. Varios modelos comparten el 320f:5000, así que la persona elige cuál es el suyo para ver su foto.
- **VIA** (Keychron y otros con firmware QMK y VIA 3): efecto, brillo y color. El teclado confirma que habla VIA antes de mostrar nada. Si un teclado habla otra versión, el informe lo cuenta y no se le escribe nada.
- **Lenovo Legion** con luz por tecla (048d:c9xx): brillo de 0 a 9 y luces del logo, dentro de la ficha de la laptop. Documentado, sin probar con una real. Los perfiles de color guardados no se tocan. Lenovo Vantage puede volver a cambiar estos ajustes si está abierto.
- **Estado:** salvo Wooting, documentado.

### Laptops

- **Cómo habla:** solo funciones públicas de Windows, iguales en todas las marcas.
- **Una sola ficha:** batería, tiempo restante, desgaste, brillo y frecuencia de su pantalla, altavoces y velocidad de escritura. El micrófono y la cámara tienen la suya.
- **Estado:** falta comprobarlo en una laptop real. Las luces de su teclado y los ventiladores no se tocan: cada marca usa órdenes propias.

### Audífonos Bluetooth, AirPods y Beats

- **Cómo habla:** Windows dice el modelo exacto y, si los audífonos se la dan, la batería.
- **Ajustes:** volumen, balance y silencio.
- **AirPods:** carga de cada uno y del estuche, de 10 en 10, y pausa al quitártelos. Dubhub solo escucha la señal que emiten por Bluetooth; no les manda nada. La cancelación de ruido se cambia en los propios audífonos: va por un canal que Windows reserva a los controladores.
- **Su micrófono:** abrirlo pasa los audífonos a sonido de llamada, con mucha menos calidad; es un límite de Bluetooth. Dubhub lo deja en reposo y solo lo abre si pulsas «Probar micrófono».
- **Volumen y balance por Bluetooth:** muchos audífonos reciben un solo volumen para los dos lados, así que el balance de Windows no les llega. Dubhub baja un lado en el sonido de cada app antes de enviarlo, y al cerrarse lo deja igual en los dos. No alcanza a las apps que toman la salida en exclusiva. Si el volumen de Windows tampoco responde, Microsoft explica [cómo apagar el volumen absoluto](https://support.microsoft.com/en-us/windows/bluetooth-volume-controls-no-longer-work-753b971f-2ba3-4149-94a6-65a2f47bf87c).
- **Estado:** en unos AirPods 4, probados el sonido con el micrófono en reposo, el volumen, el balance, la pausa y la carga, que coincide con la de un iPhone. Modelos y señal según CAPod.

### Ecualizador de lo que escuchas

- **Vale para cualquier salida:** bocinas, audífonos por cable, USB o Bluetooth. Son cinco bandas de −12 a +12 dB, con una curva por salida.
- **Cómo funciona:** es un efecto de audio (APO) en el modo normal de esa salida, sin retardo. Al subir una banda baja el resto lo justo para no saturar.
- **Si la salida ya trae efectos:** sustituye el efecto de modo; si vienen varios en fila, se suma al final. Al quitarlo, el registro queda como estaba.
- **Límites:** no alcanza a las apps que toman la salida en exclusiva ni a las que piden sonido directo. No está en la edición de Microsoft Store.
- **Estado:** sonido e instalación probados con pruebas automáticas; falta comprobarlo dentro de Windows con audífonos reales.

### Cámaras, monitores y luces de cualquier marca

- **Cámaras:** UVC. Exposición, color, nitidez y lo que cada una ofrezca.
- **Monitores:** DDC/CI. Brillo, contraste, color, entrada y volumen, si el monitor los admite y tiene DDC/CI activado en su menú.
- **Luces:** los equipos con Dynamic Lighting de Windows usan HID LampArray, el mismo canal en todas las marcas.

**El punto medio para colaborar:** si las órdenes son fijas, va en un perfil. Solo entra código al programa cuando una familia entera necesita algo que un perfil no puede hacer.

### Botones con otra función

La pestaña **Botones** cambia lo que hace un botón mientras Dubhub está abierto. No escribe nada en el aparato.

| Aparato | Qué se puede cambiar |
| --- | --- |
| Ratones | Clic de la rueda, lateral atrás y lateral adelante |
| Teclados | F1 a F24 (menos F12, reservada por Windows), teclado numérico, Pausa, Bloq Despl, Insert, Menú y teclas multimedia |
| Audífonos | Reproducir, siguiente y anterior, si el equipo los envía a Windows |
| Micrófonos | Nada por ahora: muchos botones de silencio actúan dentro del micrófono y Windows no se entera |

- **Una pulsación, una acción.** Sin secuencias, repeticiones ni tiempos. Copiar, Pegar y Recortar pantalla envían un único atajo de Windows.
- **En los juegos, todo vuelve a su función normal.** Si no se sabe qué app ocupa toda la pantalla, se trata como un juego.
- **Privacidad:** las teclas usan los atajos registrados de Windows, así que Dubhub no ve lo que escribes. El filtro del ratón existe solo si asignaste un botón.
- **Límite:** Windows no dice qué aparato envió la pulsación. El cambio vale para todos los ratones o teclados conectados.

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
| `canal` | Página y uso HID, en hexadecimal. Solo canales del fabricante. `propio` busca el que admite esas órdenes |
| `interfaz` | Número de interfaz USB, si el equipo tiene varias |
| `fuente` | De dónde salen las órdenes. Obligatoria |
| `probado` | `si` cuando alguien lo comprobó con el equipo real · `fuente` si un proyecto abierto y maduro publica las órdenes para ese número USB exacto: puede escribir, con un aviso · `no`: solo lee |
| `nota` | Una frase para la ficha, si la persona debe saber algo antes de cambiarlo |
| `forma` | Imagen 3D, de la lista en `src/res.h` |
| `metodo` | `informe` (normal) o `feature` |
| `espera` | Milisegundos entre órdenes, de 0 a 200 |
| `suma` | Suma de control: `xor 2-87 88` |

**De cada función**

| Clave | Qué es |
| --- | --- |
| `leer` | Bytes que se envían para preguntar. El primero es el número de informe |
| `responde` | Cómo empieza la respuesta. Si falta, igual que `leer`. `..` es un byte cualquiera |
| `valor` | Byte de la respuesta, contando desde 0. `6-7` une dos bytes, primero el alto |
| `mascara` | Bits que cuentan, en hexadecimal: `7f` |
| `apagado` | `4 0`: si el byte 4 vale 0, el equipo está apagado o en reposo |
| `valido` | Fuera de este rango se muestra «Sin leer» |
| `convierte` | Cambia la escala: `0-4 0-100` |
| `cargando` | `4 1 2`: carga si el byte 4 vale 1 o 2. `2 &80`: carga si ese bit está encendido |
| `leer carga` · `responde carga` | Pregunta aparte para saber si carga, cuando no viene junto al nivel |
| `nivel al cargar` | `no` si el nivel no vale mientras carga: se muestra «Cargando» |
| `unidad` | Texto junto al número |
| `escribir` | Orden para cambiarlo. `{v}` es el valor; `{alto}` y `{bajo}`, sus dos bytes; `{r} {g} {b}`, el color. Se puede repetir |
| `guardar` | Orden que se envía después. Se puede repetir |
| `rango` · `opciones` · `interruptor` · `color` | El control: `0-10 1` · `0 Bajo, 1 Alto` · `si` · `si` |
| `avanzado` | `si` lo pone en la pestaña Avanzado |

Si dos modelos son iguales, el segundo archivo lleva una sola línea: `igual = 1038-2232`.

## Términos de las marcas y de los juegos

Dubhub es independiente: ninguna marca lo patrocina ni lo respalda. Al colaborar, sigue estas reglas:

1. **No uses el programa del fabricante como fuente.** No lo descompiles ni copies su código, sus archivos, su firmware, sus logotipos ni sus imágenes. La [licencia de Logitech](https://www.logitech.com/en-us/tos/software-license-agreement), por ejemplo, prohíbe descompilar su software.
2. **Usa estándares, documentación pública o proyectos abiertos**, con su fuente y una licencia compatible con GPL-3.0.
3. **Nada de firmware, números de serie, bloqueos ni protecciones.**
4. **Nada que dé ventaja en un juego:** macros, disparo repetido, control de retroceso o teclas opuestas automáticas. Counter-Strike 2 [expulsa de sus partidas oficiales](https://www.techspot.com/news/104359-valve-bans-keyboard-automation-counter-strike-2.html) por automatizar varias acciones con una pulsación.
5. **Los nombres de marcas** solo indican compatibilidad.

Esto no es asesoría legal. Cada juego tiene sus propias reglas: si compites, revísalas también para los ajustes que se guardan en el equipo.

## Seguridad

- Los perfiles son datos: no ejecutan código.
- El motor no abre los canales de teclas ni los de llaves de seguridad, y no envía valores fuera del rango declarado. Los archivos de `mis-dispositivos/` sí pueden escribir: usa solo los que entiendas.
- Una orden equivocada puede desconfigurar un equipo. No envíes órdenes adivinadas ni de actualización de firmware.

## Antes del pull request

1. Ejecuta `.\Dubhub.exe --perfiles resultado.txt`. GitHub hace la misma revisión.
2. Di qué modelo probaste y qué funciones. Si no lo tienes, usa `fuente` o `no`, nunca `si`.
3. Comprueba que la licencia de tu fuente sea compatible con GPL-3.0.

---

<a id="english"></a>
## English

Dubhub has a small engine and one text file per device. When you plug something in, it looks for the file named after its USB number (`vendor-product.txt`, lowercase hex) and opens only that one, so the number of supported devices does not make the program heavier.

- `dispositivos/` holds community profiles. `mis-dispositivos/` holds your own; they stay on your PC and take priority.
- In the app, **Ajustes → Tu equipo → Mis dispositivos** opens your folder and lists the USB numbers and HID channels of what you have connected.
- **No coding:** press **Ajustes → Tu equipo → Enviar mis equipos** (Send my devices) to send us your device models; **Ver qué lleva** shows what is included first. To publish it instead, press **Guardar una copia en mi PC** (Save a copy on my PC), review it and paste it in a [New device](https://github.com/Dubbxd/dubhub/issues/new?template=device.yml) issue, which is public. Dubhub never sends anything by itself.
- Basic features use standards that work with any brand: USB Audio Class, DDC/CI (MCCS) for monitors, USB Video Class and HID. Advanced features usually travel over **vendor-defined HID**, which is what profiles describe.
- **Three layers:** standards (any brand), families built into the program (Logitech HID++, Razer, ASUS mice, VIA keyboards, HID LampArray) and per-model text profiles. Brands do not share one protocol.

| Brand (its own app) | How it talks | What Dubhub covers | Status |
| --- | --- | --- | --- |
| Logitech (G HUB, Options+) | HID++ 2.0: the device lists its features | Mice: DPI, polling rate, wheel, battery, lights. Keyboards: lights, Fn row, battery. Headsets: battery, sidetone, auto-off, lights. Newer headsets speak Centurion | Tested on the G Pro X Superlight 2; others documented |
| Razer (Synapse) | 90-byte messages, table of 195 exact models | DPI, polling rate, battery, lights on mice and keyboards. BlackShark V3, V3 Pro and V2 HyperSpeed: battery, sound preset, sidetone, auto-off | Documented |
| SteelSeries (GG) | Short fixed commands, in profiles | Arctis headsets and Aerox, Rival, Sensei and Prime mice. Apex keyboards: basics | Documented |
| HyperX (NGENUITY, by HP) | Different commands per product | Cloud II Wireless, Alpha Wireless, III and III S; QuadCast S and DuoCast lights. Mice and keyboards: basics | Documented |
| Corsair (iCUE) | Short command on Void and HS70 | Battery; lights on HS70. Mice and keyboards: basics | Documented |
| ASUS (Armoury Crate) | Own channel | DPI and polling rate on 24 mouse IDs; ROG Cetra SpeedNova; AURA boards | Cetra tested; others documented |
| VIA keyboards | VIA 3 over raw HID | Light effect, brightness, color | Documented |

- **Documented** means a mature open project publishes the commands for that exact model, but nobody has confirmed them in Dubhub on real hardware yet. The app says so.
- Keys: `nombre` name · `tipo` type (`raton` mouse, `teclado` keyboard, `auriculares` headset, `microfono` microphone) · `canal` HID page:usage · `fuente` source · `probado` tested (`si` yes, `fuente` documented by a mature open project for that exact USB number, `no` read-only) · `nota` note shown on the device page · `interfaz` USB interface · `mascara` bit mask · `apagado` "byte value" that means off · `leer` read request · `responde` reply prefix · `valor` byte in the reply (from 0, including the report ID) · `valido` valid range · `convierte` scale · `cargando` "byte value" that means charging (`&80` for a bit) · `leer carga` and `responde carga` separate charging request · `nivel al cargar` `no` if the level is not valid while charging · `unidad` unit · `escribir` write request, with `{v}` as the value or `{r} {g} {b}` as a color · `guardar` save request · `rango` range · `opciones` choices · `interruptor` switch · `color` color picker · `avanzado` advanced · `igual` same as another file.
- **Buttons:** the Botones tab gives another function to mouse side buttons, function, numpad and media keys while Dubhub is open. One press does one action: no sequences, repeats or timing. Inside games every button goes back to normal. Keys use Windows registered hotkeys, so Dubhub never sees what you type.
- **Vendor and game terms:** do not decompile vendor software or copy its code, files, firmware, logos or images. Use standards, public documentation or open projects with a compatible license. No firmware commands, and nothing that automates play. Dubhub is independent and not endorsed by any brand. This is not legal advice.
- Profiles with `probado = no` are read-only until someone confirms them on real hardware.
- Run `.\Dubhub.exe --perfiles result.txt` before opening a pull request. Never submit guessed or firmware-update commands.

## Fuentes · Sources

- [USB HID Usage Tables](https://www.usb.org/sites/default/files/documents/hut1_12v2.pdf)
- [Windows USB Audio 2.0](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/usb-2-0-audio-drivers) · [Dynamic Lighting](https://learn.microsoft.com/en-us/windows-hardware/design/component-guidelines/dynamic-lighting-devices)
- [Logitech HID++ (Solaar)](https://github.com/pwr-Solaar/Solaar/blob/master/docs/features.md) · [HeadsetControl](https://github.com/Sapd/HeadsetControl) · [OpenRazer](https://github.com/openrazer/openrazer) · [libratbag](https://github.com/libratbag/libratbag) · [rivalcfg](https://github.com/flozz/rivalcfg) · [VIA](https://www.caniusevia.com/docs/specification) · [QMK](https://github.com/qmk/qmk_firmware)
