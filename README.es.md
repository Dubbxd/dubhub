<p align="center"><img src="docs/banner-es.jpg" alt="dubhub. Todo tu setup. Un solo hub." width="100%"></p>

<p align="center"><a href="README.md">English</a> · <b>Español</b></p>

**Dubhub** es una app pequeña y nativa para Windows que detecta tu micrófono, audífonos, cámara, monitor, mouse y teclado, y te deja ajustarlos desde un solo lugar. Vive junto al reloj. Sin cuenta y sin navegador integrado.

> **Versión temprana.** Lee [Seguridad](#seguridad) antes de activar el filtro de voz o el ecualizador.

<p align="center"><img src="docs/captura.png" alt="Portada de Dubhub" width="820"></p>

<p align="center"><img src="docs/microfono.png" alt="Pantalla del micrófono" width="405"> <img src="docs/teclado.png" alt="Pantalla del teclado" width="405"></p>

## Qué hace

- **Micrófono:** nivel, silencio, perfiles de voz, ecualizador y reducción de ruido con IA ([RNNoise](https://github.com/xiph/rnnoise)), todo procesado en tu PC.
- **Sonido:** volumen por aparato y por app, ecualizador opcional, aviso de «estás en silencio» y pulsar para hablar.
- **Cámara:** brillo, contraste y los demás controles que ofrezca tu cámara, con vista en vivo.
- **Monitor:** brillo, contraste, entrada y frecuencia por DDC/CI, y horario de día y noche.
- **Mouse y teclado:** ajustes de algunos modelos Logitech y Wooting; velocidad de escritura de Windows para cualquier teclado.
- **Colores:** paletas suaves o tus propios dos o tres colores, también a juego con las luces de tu equipo, en claro y oscuro.
- **Laptop:** batería y su desgaste, brillo de la pantalla y altavoces en una sola ficha.
- **Portada:** elige qué equipos salen, en qué orden y cuál va en grande.
- **Modos automáticos:** cambia de perfil al abrir un juego, Discord u OBS.

## Equipos compatibles

Lo que usa los controles normales de Windows para audio, cámara o DDC/CI funciona en alguna medida. Estos tienen soporte adicional:

| Equipo | Qué se puede ajustar | Estado |
|---|---|---|
| Blue Yeti | Nivel, silencio y filtro de voz | Probado |
| Cámara Game Factor WG400 | Imagen y vista en vivo | Probado |
| Monitores ZOWIE XL y Lenovo T2424p | Controles DDC/CI | Probado, menos el cambio de entrada |
| ROG Cetra SpeedNova | Batería, modos y luces | Probado |
| AirPods 4 | Calidad del sonido, volumen, balance, batería de cada pieza y pausa al quitártelos | Probado |
| Wooting Two HE | Accionamiento, gatillo rápido y luces | Probado |
| Logitech G Pro X Superlight 2 | DPI y tasa de sondeo | Probado |
| Otros mouse Logitech con HID++, como el G705 | DPI, tasa de sondeo y luces | Sin probar |
| Placas ASUS con AURA (0b05:19af, 0b05:1939) | Efecto y color de las luces, también en conectores ARGB | Detección probada en 19af; luces sin probar |
| Razer Viper V2 Pro | DPI, tasa de sondeo y batería | Sin probar |
| Razer BlackShark V3, V3 Pro y V2 HyperSpeed | Batería, sonido, escucharte y apagado automático; cancelación de ruido y mezcla juego/chat en el Pro | Sin probar |
| Logitech G Pro X 2, G Pro X 3, G522, G325 y Astro A20 X | Batería; escucharte, apagado, ecualizador y luces según el modelo | Sin probar |
| Astro A50 (Gen 4 y Gen 5), Audeze Maxwell, Sony INZONE y PULSE 3D | Batería | Sin probar |
| Astro A30 | Batería, ecualizador, mezcla juego/chat, escucharte y filtro de ruido | Sin probar |
| Teclados Akko y compatibles con receptor de 2,4 GHz (3151:4011) | Batería y luces | Sin probar |
| HyperX QuadCast S y DuoCast | Luz apagada, de un color o de dos | Sin probar |
| SteelSeries Arctis Nova 5, HyperX Cloud III S | Batería (solo lectura) | Sin probar |

**Añade tu equipo:** sus funciones son un pequeño archivo de texto, sin compilar código. Dubhub abre solo el archivo de lo que tienes conectado. [Cómo escribirlo](docs/DISPOSITIVOS.md).

También reconoce por su nombre más de 250 modelos populares. Reconocerlos no significa que tengan controles adicionales.

## Cómo instalarlo

Descarga `Dubhub-Instalar.exe` (unos 7.5 MB) desde [Releases](https://github.com/Dubbxd/dubhub/releases). Es una beta ([cómo se numeran las versiones](docs/VERSIONES.md)): por ahora solo se ha probado en un PC.

- Necesita Windows 10 u 11 de 64 bits. Se instala solo para tu usuario y no pide permiso de administrador.
- Aún no está firmado, así que Windows puede mostrar «Windows protegió su PC». Descárgalo solo de este repositorio; luego elige **Más información → Ejecutar de todas formas**. Si tienes Smart App Control activado, Windows puede bloquearlo.
- Para actualizar, abre el instalador nuevo: conserva tus ajustes y dispositivos. Para quitarlo, usa **Configuración → Aplicaciones**.

## Cómo compilarlo

Necesitas Windows 10 u 11 de 64 bits y [MinGW-w64](https://winlibs.com/) (g++) en el `PATH`.

```powershell
.\compilar.cmd
.\probar.cmd
```

El primero crea `Dubhub.exe` y `filtro\DubhuvFiltro.dll`. El segundo pasa las pruebas del motor de voz y del filtro. Deja la carpeta `filtro` junto al programa. Con [NSIS 3](https://nsis.sourceforge.io/) en el `PATH`, `.\instalador.cmd` crea el instalador.

## Seguridad

- **El filtro de voz es opcional y viene apagado.** Para que Discord u OBS reciban tu voz procesada, instala un componente de audio dentro de Windows. Pide permiso de administrador.
- **El ecualizador de lo que escuchas también es opcional.** Usa el mismo componente en la salida que elijas y sustituye ahí las mejoras de sonido de Windows. No graba ni envía nada.
- **Ese componente no está firmado.** Para que Windows lo cargue, Dubhub desactiva la protección de audio (`DisableProtectedAudioDG`) en todo el PC. Eso permite cargar también otros componentes de audio sin firma, y algún contenido protegido podría no reproducirse.
- Al quitar los dos se restauran los valores anteriores. El resto de la app funciona sin ellos.
- Los ajustes de los aparatos se escriben en ellos. Antes de cambiar un teclado Wooting, Dubhub guarda una copia de sus ajustes en `teclado-original.txt`.

## Privacidad

Dubhub no lleva telemetría ni envía datos de tu equipo por su cuenta. Si envías un reporte desde la app, llega a la base de datos de Dubhub con lo que escribas, tu versión de Dubhub y de Windows y, si no lo desmarcas, los modelos y canales de tus equipos; no se guarda tu dirección IP. Lo explica la [política de datos](PRIVACIDAD.md). En las versiones sin servidor configurado, el botón abre GitHub. Si lo pusiste con el instalador, una vez al día pregunta a GitHub si hay una versión nueva, comprueba su firma y se actualiza cuando no lo usas; se apaga en Ajustes, General. También descarga una sola vez la foto de cada modelo que reconoce, y se apaga en el mismo lugar. Solo abre una página cuando tú lo pides. Con su ventana abierta escucha el micrófono para mostrar tu nivel; solo guarda sonido, en memoria, cuando pulsas «Probar mi voz». El informe de equipo solo se crea si lo pides, se queda en tu PC y tú decides si lo compartes. Tus ajustes se guardan en `config.txt`, junto al programa.

## Colabora

Se agradecen avisos de fallos, equipos nuevos y traducciones. Empieza por [CONTRIBUTING.md](CONTRIBUTING.md), que está en inglés y español.

## Licencia

Copyright © 2026 Dubbxd y quienes colaboran en Dubhub.

[GPL-3.0](LICENSE), solo versión 3. Puedes usar, cambiar y compartir Dubhub; si distribuyes una versión modificada, debes compartir su código con la misma licencia. Se ofrece sin ninguna garantía. Las partes de terceros conservan la suya: mira [THIRD-PARTY.md](THIRD-PARTY.md).

Los nombres de productos y marcas son de sus dueños. Dubhub no está afiliado a ellos ni cuenta con su respaldo.
