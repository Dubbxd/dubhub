# Protocolos y equipos populares

Qué idioma habla cada equipo, qué hace Dubhub hoy con él y de dónde sale cada dato. Revisado el 29 de diciembre de 2026.

Para añadir un equipo, lee [DISPOSITIVOS.md](DISPOSITIVOS.md). Este documento sirve para decidir **qué conviene añadir después**.

## La regla

No existe un protocolo único para todas las marcas. Por eso Dubhub prueba en este orden y se queda con el primero que sirve:

1. **Estándar.** Vale para cualquier marca, sin conocer el modelo.
2. **Familia que se describe sola.** El equipo dice qué funciones tiene, así que un mismo código sirve para modelos que aún no existen.
1. **Familia con tabla.** El idioma es el mismo, pero hay que saber qué admite cada número USB.
2. **Modelo.** Órdenes fijas de un solo equipo, en un perfil de texto.

Una función nueva solo entra si cumple todo esto:

- Un proyecto abierto la publica para **ese número USB exacto**, o el propio equipo la anuncia.
- Se revisaron los **avisos de fallos abiertos** de ese proyecto. Que las órdenes estén publicadas no basta: las de la luz del Pulsefire Haste lo estaban y le quitaban al ratón su velocidad.
- Se sabe **cómo volver atrás**. Nada de firmware, número de serie ni restablecer de fábrica.
- No se copia código. Se aprende el formato y se escribe aparte, respetando la licencia de cada proyecto.

## Protocolos por tipo de equipo

### Estándar

| Protocolo | Equipos | Qué permite | Dubhub hoy |
| --- | --- | --- | --- |
| Audio de Windows (USB Audio) | Micrófonos y audífonos | Volumen, silencio y balance | Sí |
| [UVC](https://www.usb.org/document-library/video-class-v15-document-set) | Cámaras | Exposición, enfoque, color y nitidez | Sí |
| [DDC/CI](https://learn.microsoft.com/en-us/windows/win32/monitor/monitor-configuration) | Monitores | Brillo, contraste, color, entrada y volumen | Sí |
| [HID LampArray](https://learn.microsoft.com/en-us/windows-hardware/design/component-guidelines/dynamic-lighting-devices) (Dynamic Lighting) | Teclados, ratones, audífonos, micrófonos y más | Luz de color con las mismas órdenes en todas las marcas | Sí |
| HID | Ratones y teclados | Puntero, botones y escritura de Windows | Sí |

Microsoft nombra a Acer, ASUS ROG, HP (OMEN, Victus y HyperX), Logitech, Razer, SteelSeries y Twinkly como participantes en Dynamic Lighting. Es una lista de 2024 y no significa que todos sus modelos lo admitan: Dubhub se lo pregunta a cada equipo.

### Familias

| Familia | Marcas y equipos | ¿Se describe sola? | Dubhub hoy | Fuente |
| --- | --- | --- | --- | --- |
| HID++ 2.0 | Ratones, teclados y audífonos Logitech anteriores a Centurion | Sí | Sí | Solaar, libratbag |
| Centurion | Audífonos Logitech nuevos: G Pro X 2, G Pro X 3, G522, G325 y ASTRO A20 X | Sí | Sí, 6 números | HeadsetControl |
| VIA | Teclados Keychron y otros con QMK | Sí | Sí | [the-via](https://github.com/the-via/keyboards) |
| Razer de 90 bytes | Ratones, teclados y accesorios Razer | No, tabla de 195 modelos | Sí | OpenRazer |
| Razer BlackShark | V3, V3 Pro, V2 HyperSpeed, V2 Pro 2.4 y V3 X; hay al menos tres variantes del idioma | No | Sí, V3, V3 Pro y V2 HyperSpeed (6 números) | Propuestas de OpenRazer sin integrar: [2794](https://github.com/openrazer/openrazer/pull/2794), [2974](https://github.com/openrazer/openrazer/pull/2974), [2862](https://github.com/openrazer/openrazer/pull/2862) y [2899](https://github.com/openrazer/openrazer/pull/2899) |
| Wooting | Todos los Wooting | Sí | Sí | [SDK oficial](https://github.com/WootingKb/wooting-rgb-sdk), OpenRGB |
| SteelSeries Arctis | Audífonos, una variante por generación | No | Sí, por perfiles | HeadsetControl |
| SteelSeries ratones | Rival, Aerox, Prime y Sensei | No | Sí, por perfiles | rivalcfg |
| SteelSeries Apex | Luces y activación de las teclas | No | **No** | OpenRGB, OpenMouse teclados |
| Corsair Bragi | Ratones, teclados y audífonos Corsair recientes | En parte | **No** | ckb-next, HeadsetControl, OpenMouse |
| Corsair Void | Audífonos Void y HS70 | No | Sí, por perfiles | HeadsetControl |
| HyperX audífonos | Cloud, una variante por modelo | No | Sí, por perfiles | HeadsetControl |
| HyperX NGENUITY 3 | Pulsefire Haste 2 S y Haste 2 Wireless | No | **No** | OpenMouse |
| ASUS ROG ratones | Gladius, Keris, Chakram y Strix | No | Sí, 24 números | libratbag |
| ASUS ROG teclados | Azoth y Falchion | No | **No** | OpenRGB |
| Ratones ligeros de marca pequeña | Lamzu, Pulsar, VAXEE, WLMouse, Endgame Gear, Finalmouse, ATK y VGN | Varía | **No** | OpenMouse |
| NZXT Function 2 | Teclados Function 2 | En parte: contesta a cada orden | Sí, 3 números: color y brillo, solo si contesta a la consulta de brillo | [Captura de NZXT CAM](https://gitlab.com/CalcProgrammer1/OpenRGB/-/issues/5593) |
| EVision | Varios Redragon y otros teclados que Windows llama «RGB Keyboard» (320F) | Sí | Sí, 6 números: efecto, color, brillo y velocidad, solo si contesta a la lectura. Sin probar | [OpenRGB](https://gitlab.com/CalcProgrammer1/OpenRGB), [rgb_keyboard](https://github.com/dokutan/rgb_keyboard), [PeriHub](https://github.com/hex-dump/perihub) |
| Lenovo Spectrum | Laptops Legion con luz por tecla (048d:c9xx) | Sí, contesta si es compatible | Sí: brillo y luces del logo, sin probar con una real | [Lenovo Legion Toolkit](https://github.com/BartoszCichecki/LenovoLegionToolkit) |
| Pantalla del Akko 5098B | Modelos 1923 y 2254, por cable | Sí, dice su modelo | Sí: hora e imagen propia, sin probar con uno real | Controlador web de Akko, [sharkfin](https://github.com/dniminenn/sharkfin) |
| Teclas y lados del Akko 5098B | Modelo 1923, por cable | Sí, dice su modelo | Sí: un color por tecla y luces laterales, sin probar con uno real | Controlador web de Akko, [sharkfin](https://github.com/dniminenn/sharkfin) |
| Sony INZONE | H5 y H9 II | No | **No** | HeadsetControl |
| Apple por proximidad | AirPods | Sí, solo escuchar | Sí | [CAPod](https://github.com/d4rken-org/capod) |

Las marcas pequeñas de ratones no comparten un solo idioma: hay varios, y dos modelos de la misma marca pueden usar distintos. Conviene ir una por una.

## Los más usados

El porcentaje es la parte de jugadores profesionales que usa cada equipo, redondeado y según las [estadísticas de ProSettings](https://prosettings.net/gear/stats/) leídas el 29 de diciembre de 2026. **Sirve para ordenar prioridades, no representa a todo el mundo:** quien compra para la escuela o la oficina elige otras cosas, y otras páginas dan otro orden. No encontramos una estadística equivalente de micrófonos ni de cámaras.

- **Completo:** Dubhub cambia sus ajustes principales.
- **Parcial:** cambia algunos; falta algo importante, que se indica.
- **Básico:** solo lo estándar.

Salvo donde dice *probado*, falta comprobarlo con el equipo real.

### Ratones

| Equipo | Uso | USB | Protocolo | Dubhub hoy | Fuente |
| --- | --- | --- | --- | --- | --- |
| Logitech G Pro X Superlight 2 | 12 % | 046d:c09b | HID++ 2.0 | Completo, probado | OpenMouse |
| Razer Viper V4 Pro | 10 % | 1532:00e5, 1532:00e6 | Razer | Completo | OpenRazer |
| Razer Viper V3 Pro | 10 % | 1532:00c0, 1532:00c1 | Razer | Completo | OpenRazer |
| Logitech G Pro X Superlight | 8 % | 046d:c094 | HID++ 2.0 | Completo | libratbag |
| Logitech G Pro X2 Superstrike | 7 % | 046d:c0a8 | HID++ 2.0 | Parcial: falta el gatillo | OpenMouse |
| Razer DeathAdder V4 Pro | 6 % | 1532:00be, 1532:00bf | Razer | Completo | OpenRazer |
| Razer DeathAdder V3 Pro | 3 % | 1532:00b6, 1532:00b7 | Razer | Completo | OpenRazer |
| Logitech G Pro X3 Superstrike | 2 % | 046d:c54f | HID++ 2.0 | Parcial: falta el gatillo | OpenMouse |
| Lamzu Maya X | 2 % | 373e:001c, 373e:001d, 373e:001e | Lamzu | Básico | OpenMouse |
| ZOWIE EC2-CW | 1 % | | No está en los proyectos revisados | Básico | |

### Teclados

| Equipo | Uso | USB | Protocolo | Dubhub hoy | Fuente |
| --- | --- | --- | --- | --- | --- |
| Wooting 80HE+ | 17 % | 31e3:1410 | Wooting | Completo | OpenMouse teclados |
| Razer Huntsman V3 Pro TKL | 14 % | 1532:02a7 | Razer | Parcial: falta la activación | OpenRazer; activación en OpenMouse teclados |
| Wooting 60HE+ | 9 % | 31e3:1320 | Wooting | Completo | OpenRGB |
| Wooting 60HE v2 | 8 % | 31e3:1340 | Wooting | Completo | OpenRGB |
| Razer Huntsman V3 Pro Mini | 3 % | 1532:02b0 | Razer | Parcial: falta la activación | OpenRazer; activación en OpenMouse teclados |
| Logitech G Pro X TKL Rapid | 3 % | 046d:c35b | HID++ 2.0 | Parcial: falta la activación | OpenMouse teclados |
| Logitech G Pro X TKL | 2 % | 046d:c352 | HID++ 2.0 | Lo que el teclado anuncie | OpenMouse teclados |
| SteelSeries Apex Pro TKL | 2 % | 1038:1614, 1038:1628, 1038:1642 | SteelSeries Apex | Básico | OpenRGB |
| ASUS ROG Falchion Ace 75 HE | 2 % | | No está en los proyectos revisados | Básico | |

En Wooting se probó el Two HE; los demás usan el mismo canal.

### Audífonos

| Equipo | Uso | USB | Protocolo | Dubhub hoy | Fuente |
| --- | --- | --- | --- | --- | --- |
| Razer BlackShark V3 Pro | 17 % | 1532:0576, 1532:0577 | Razer BlackShark | Completo | [Propuesta 2794](https://github.com/openrazer/openrazer/pull/2794) |
| Razer BlackShark V2 Pro (versión con Bluetooth) | 12 % entre las dos | 1532:0555 | Razer BlackShark | Básico | [Propuesta 2862](https://github.com/openrazer/openrazer/pull/2862) |
| Razer BlackShark V2 Pro (primera versión) | | 1532:0528 | Solo se conoce la batería | Básico | [Aviso 1280](https://github.com/openrazer/openrazer/issues/1280) |
| HyperX Cloud II (cable) | 11 % | | Audio USB | Básico: es casi todo lo que tiene | |
| Logitech G Pro X 2 | 7 % | 046d:0af7 | Centurion | Parcial: falta el ecualizador | HeadsetControl |
| Logitech G Pro X inalámbricos | 2 % | 046d:0aba | HID++ 2.0 | Completo | HeadsetControl |
| HyperX Cloud III | 3 % | 03f0:089d | HyperX | Completo | HeadsetControl |
| HyperX Cloud II Wireless | 2 % | 03f0:0696, 03f0:018b, 0951:1718 | HyperX | Completo | HeadsetControl |
| ASUS ROG Delta II | 2 % | | No está en los proyectos revisados | Básico | |

### Audífonos recientes con fuente abierta

No salen en la estadística, pero ya hay quien publica cómo hablan.

| Equipo | USB | Protocolo | Dubhub hoy | Fuente |
| --- | --- | --- | --- | --- |
| Razer BlackShark V3 | 1532:0579, 1532:057a | Razer BlackShark | Completo | [Propuesta 2794](https://github.com/openrazer/openrazer/pull/2794) |
| Razer BlackShark V2 HyperSpeed | 1532:0565, 1532:056e | Razer BlackShark | Completo | [Propuesta 2974](https://github.com/openrazer/openrazer/pull/2974) |
| Razer BlackShark V3 X | 1532:057c, 1532:057d | Razer BlackShark, otra variante | Básico | [Propuesta 2899](https://github.com/openrazer/openrazer/pull/2899) |
| Logitech G Pro X 3 | 046d:0b45 | Centurion | Completo | HeadsetControl |
| Logitech G522 | 046d:0b18 | Centurion | Completo | HeadsetControl |
| Logitech G325 | 046d:0b21 | Centurion | Completo | HeadsetControl |
| ASTRO A20 X | 046d:0b35, 046d:0b2e | Centurion | Parcial: solo batería, es lo que se conoce | HeadsetControl |
| ASTRO A50 Gen 5 | 046d:0b1c | ASTRO propio | Parcial: solo batería | HeadsetControl |
| Corsair Void Wireless V2 | 1b1c:2a08 | Corsair Bragi | Parcial: solo batería | HeadsetControl |
| Corsair Virtuoso Max | 1b1c:2a02 | Corsair Bragi | Parcial: solo batería | HeadsetControl |
| Corsair HS80 Max | 1b1c:0a97 | Corsair Bragi | Parcial: solo batería | HeadsetControl |
| HyperX Cloud Alpha 2 Wireless | 03f0:08be | HyperX | Parcial: solo batería | HeadsetControl |
| SteelSeries Arctis GameBuds | 1038:230a | SteelSeries Arctis | Parcial: solo batería | HeadsetControl |
| Audeze Maxwell | 3329:4b19 | Audeze | Parcial: solo batería | HeadsetControl |
| Sony INZONE H9 II | 054c:0fa8 | Sony INZONE | Parcial: solo batería | HeadsetControl |

### Monitores, micrófonos y cámaras

| Equipo | Protocolo | Dubhub hoy | Qué queda fuera |
| --- | --- | --- | --- |
| Monitores ZOWIE XL (18 % el XL2566K) y Alienware | DDC/CI | Lo que el monitor admita | DyAc y los perfiles de cada marca |
| HyperX QuadCast S y DuoCast | Audio USB y luz propia | Audio y luces | |
| HyperX QuadCast 2 S (03f0:02b5) | Audio USB y luz propia | Audio | Las luces: documentadas en OpenRGB |
| Blue Yeti, Shure, Rode, Elgato Wave y otros por USB | Audio USB | Volumen, silencio y los efectos de Dubhub | Las funciones del programa de su marca |
| Cámaras Logitech, Razer, Elgato y otras por USB | UVC | Lo que la cámara admita | Encuadre con IA y HDR propios |

## Fallos conocidos que hay que respetar

| Equipo | Qué pasa | Qué hacemos | Aviso |
| --- | --- | --- | --- |
| HyperX Pulsefire Haste | Al cambiar la luz, el ratón deja de usar su DPI | No tocamos la luz | [OpenRGB 4560](https://gitlab.com/CalcProgrammer1/OpenRGB/-/issues/4560) |
| Razer BlackShark V3 Pro | En Linux el receptor no responde si no se conecta como lo hace Windows. En Windows calló una vez, al hablarle cerca de 1 s después de conectarlo | Dubhub espera 4 segundos antes de hablarle, separa las preguntas y pide la batería cada 15 minutos como mucho. Falta probarlo con uno real | [661](https://github.com/Sapd/HeadsetControl/issues/661) |
| Logitech G305 | Rechaza leer su memoria si nunca se escribió en ella | Comprobar con uno real | [447](https://github.com/OpenMouse-Project/mouse-protocol/issues/447) |
| Logitech Superlight 2 | Otro programa no pudo guardar DPI en la memoria del ratón | El cambio en Dubhub sí se probó con uno real | [473](https://github.com/OpenMouse-Project/mouse-protocol/issues/473) |
| Razer Basilisk V3 Pro | Un modo de la rueda la deja trabada | No ofrecemos ese ajuste | [452](https://github.com/OpenMouse-Project/mouse-protocol/issues/452) |
| SteelSeries Arctis Nova 7 | Tras actualizar su firmware, un programa dejó de reconocerlos | Pedir un informe si no aparecen | [482](https://github.com/Sapd/HeadsetControl/issues/482) |

## Qué conviene añadir, en orden

Pesa cuántos modelos cubre, cuánta gente los usa y qué tan firme es la fuente.

Los audífonos Razer BlackShark y Logitech Centurion encabezaban esta lista y ya están en Dubhub, a falta de que alguien los confirme con el equipo real. Del G Pro X 2 falta el ecualizador: escribirlo reemplaza la curva que el usuario tiene guardada en los audífonos, así que espera a poder devolverla.

3. **Activación de las teclas en Razer Huntsman V3 y SteelSeries Apex Pro.** Dubhub ya tiene la pantalla, la de Wooting. Hay fuente, pero casi ningún modelo está comprobado con el teclado real.
4. **Corsair Bragi.** Abre tres tipos de equipo de una marca que hoy está casi toda en básico. Empezar por los audífonos.
3. **Audífonos sueltos por perfil.** Cloud Alpha 2, GameBuds y los que tengan órdenes fijas. Poco trabajo cada uno.
4. **HyperX Haste 2 y ratones ligeros.** Solo los modelos que OpenMouse marca como comprobados con el equipo real.

**Fuera de alcance por ahora:** lo que exige un controlador en el núcleo de Windows, como las luces de la memoria RAM, muchas de las tarjetas gráficas y la cancelación de ruido de los AirPods.

## Fuentes

Cada número USB de las tablas se busca en la lista del proyecto que se cita (los que citan una propuesta o un aviso se revisan ahí), y lo que dice «Dubhub hoy» se compara con [`src/razer.txt`](../src/razer.txt) y [`dispositivos/`](../dispositivos). Para repetirlo:

```
python docs/protocolos.py CARPETA_CON_LOS_PROYECTOS
```

| Proyecto | Licencia | Versión revisada |
| --- | --- | --- |
| [HeadsetControl](https://github.com/Sapd/HeadsetControl) | GPL-3.0 | 8607b29 |
| [OpenRGB](https://gitlab.com/CalcProgrammer1/OpenRGB) | GPL-2.0 | 04aeccb |
| [OpenRazer](https://github.com/openrazer/openrazer) | GPL-2.0 | d2ef627 |
| [OpenMouse](https://github.com/OpenMouse-Project/mouse-protocol) | AGPL-3.0 | e7146e1 |
| [OpenMouse teclados](https://github.com/OpenMouse-Project/keyboard-protocol) | AGPL-3.0 | fe76666 |
| [libratbag](https://github.com/libratbag/libratbag) | MIT | f77322f |
| [Solaar](https://github.com/pwr-Solaar/Solaar) | GPL-2.0 | e7304c4 |
| [ckb-next](https://github.com/ckb-next/ckb-next) | GPL-2.0 | e22eaf2 |
| [rivalcfg](https://github.com/flozz/rivalcfg) | WTFPL | 189ff05 |

¿Tienes uno de estos equipos? Lo que más ayuda es un informe desde **Ajustes** en Dubhub: así pasa de documentado a probado.

## English

This page lists the protocol each popular device speaks, what Dubhub does with it today and where that comes from. Dubhub tries open standards first (USB Audio, UVC, DDC/CI, HID LampArray), then families where the device reports its own features (Logitech HID++ and Centurion, VIA, Wooting), then families that need a model table (Razer), and finally single-model text profiles.

A feature is added only when an open project publishes it for that exact USB ID or the device reports it, that project's open issues were checked, and we know how to undo it. **Completo** means the main settings work, **Parcial** means some are missing and **Básico** means standard features only. Unless marked *probado*, it has not been confirmed on real hardware.

Razer BlackShark V3, V3 Pro and V2 HyperSpeed and Logitech Centurion headsets are already in, documented but not yet confirmed on real hardware. Next families, in order: key actuation on Razer Huntsman V3 and SteelSeries Apex Pro, then Corsair Bragi.
