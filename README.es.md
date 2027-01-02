<p align="center"><img src="docs/banner-es.jpg" alt="dubhub. Todo tu setup. Un solo hub." width="100%"></p>

<p align="center"><a href="README.md">English</a> · <b>Español</b></p>

<p align="center"><b>Dubhub</b> es una app pequeña y nativa para Windows que detecta tu micrófono, audífonos, cámara, monitor, mouse y teclado, y te deja ajustarlos desde un solo lugar.</p>

<p align="center"><a href="https://github.com/Dubbxd/dubhub/releases"><img src="docs/descargar.png" alt="Descargar para Windows" height="48"></a> &nbsp; <a href="https://apps.microsoft.com/detail/9PNQ34C44TGX"><img src="https://get.microsoft.com/images/es%20dark.svg" alt="Obtener en Microsoft" height="48"></a></p>

<p align="center">Gratis y de código abierto · Windows 10 y 11 · Unos 8 MB · Sin cuenta<br><sub>Es una beta. <a href="#cómo-instalarlo">¿Qué descarga me conviene?</a></sub></p>

<p align="center"><picture><source media="(prefers-color-scheme: dark)" srcset="docs/captura-oscura.webp"><img src="docs/captura.webp" alt="Portada de Dubhub con el micrófono en grande y los demás equipos debajo" width="100%"></picture></p>

## Qué hace

<table>
  <tr>
    <td width="33%" valign="top"><b>Micrófono</b><br>Nivel, silencio, perfiles de voz, ecualizador y reducción de ruido con IA (<a href="https://github.com/xiph/rnnoise">RNNoise</a>), en tu PC.</td>
    <td width="33%" valign="top"><b>Sonido</b><br>Volumen por aparato y por app, ecualizador opcional, aviso de «estás en silencio» y pulsar para hablar.</td>
    <td width="33%" valign="top"><b>Cámara</b><br>Brillo, contraste y lo demás que ofrezca tu cámara, con vista en vivo.</td>
  </tr>
  <tr>
    <td width="33%" valign="top"><b>Monitor</b><br>Brillo, contraste, entrada y frecuencia, y horario de día y noche.</td>
    <td width="33%" valign="top"><b>Mouse y teclado</b><br>DPI, luces y teclas según el modelo. Los botones extra pueden hacer otra tarea.</td>
    <td width="33%" valign="top"><b>Colores</b><br>Paletas suaves o tus propios colores, a juego con las luces de tu equipo.</td>
  </tr>
  <tr>
    <td width="33%" valign="top"><b>Laptop</b><br>Batería y su desgaste, brillo de la pantalla y altavoces en una sola ficha.</td>
    <td width="33%" valign="top"><b>Modos automáticos</b><br>Cambia de perfil al abrir un juego, Discord u OBS.</td>
    <td width="33%" valign="top"><b>Ayuda a mano</b><br>Con <b>?</b> o F1 reportas un problema o envías los datos de tus equipos.</td>
  </tr>
</table>

El filtro de voz y el ecualizador son opcionales y cambian un ajuste de audio de Windows: lee [Seguridad](#seguridad) antes de activarlos.

<p align="center"><picture><source media="(prefers-color-scheme: dark)" srcset="docs/microfono-oscuro.webp"><img src="docs/microfono.webp" alt="Pantalla del micrófono: nivel, silencio y perfiles de voz" width="49%"></picture> <picture><source media="(prefers-color-scheme: dark)" srcset="docs/teclado-oscuro.webp"><img src="docs/teclado.webp" alt="Pantalla del teclado: perfiles y punto de activación" width="49%"></picture></p>

## Equipos compatibles

Lo que usa los controles normales de Windows para audio, cámara o monitor (DDC/CI) funciona en alguna medida. Estos tienen funciones adicionales y **se probaron con el aparato real**:

| Equipo | Qué se puede ajustar |
|---|---|
| Blue Yeti | Nivel, silencio y filtro de voz |
| Cámara Game Factor WG400 | Imagen y vista en vivo |
| Monitores ZOWIE XL y Lenovo T2424p | Controles DDC/CI, menos el cambio de entrada, que falta probar |
| ROG Cetra SpeedNova | Batería, modos y luces |
| AirPods 4 | Calidad del sonido, volumen, balance, batería de cada pieza y pausa al quitártelos |
| Wooting Two HE | Punto de activación, Rapid Trigger y luces |
| Logitech G Pro X Superlight 2 | DPI y tasa de sondeo |

<details>
<summary><b>Ver los equipos documentados, aún sin probar</b> (Logitech, Razer, SteelSeries, HyperX, Corsair, ASUS, Astro, NZXT y más)</summary>

<br>

**Documentado** quiere decir que un proyecto de código abierto publica las órdenes de ese modelo o familia, pero nadie las ha confirmado en Dubhub con el aparato real. La app lo avisa en la ficha de cada equipo.

| Equipo | Qué se puede ajustar |
|---|---|
| Otros mouse, teclados y audífonos Logitech con HID++ | DPI, tasa de sondeo, batería, escucharte y luces, según lo que diga cada aparato; dos o tres colores a la vez si sus luces lo permiten |
| Mouse y teclados Razer (195 números USB) | DPI, tasa de sondeo, batería y luces, según el modelo |
| Audífonos SteelSeries Arctis; mouse Aerox, Rival, Sensei 310 y Prime | Batería, escucharte, DPI, tasa de sondeo y luces, según el modelo |
| HyperX Cloud II Wireless, Alpha Wireless, III y III S; QuadCast S y DuoCast | Batería, escucharte o luces, según el modelo |
| Audífonos Corsair Void, HS70, HS80 Max y Virtuoso | Batería |
| Mouse ASUS ROG y TUF (24 números USB) | DPI y tasa de sondeo |
| Placas ASUS con AURA (0b05:19af, 0b05:1939) | Efecto y color de las luces, también en conectores ARGB. La detección sí se probó en 19af |
| Razer BlackShark V3, V3 Pro y V2 HyperSpeed | Batería, sonido, escucharte y apagado automático; cancelación de ruido y mezcla juego/chat en el Pro |
| Logitech G Pro X 2, G Pro X 3, G522, G325 y Astro A20 X | Batería; escucharte, apagado, ecualizador y luces según el modelo |
| Astro A50 (Gen 4 y Gen 5), Audeze Maxwell, Sony INZONE y PULSE 3D | Batería |
| Astro A30 | Batería, ecualizador, mezcla juego/chat, escucharte y filtro de ruido |
| Redragon y otros teclados con chip EVision («RGB Keyboard», 320F) | Efectos, color, brillo y velocidad de las luces |
| Teclado NZXT Function 2 | Color y brillo de las luces |
| Akko 5098B con su cable | Un color por tecla, luces laterales, efectos y su dirección, hora de la pantalla y una imagen propia en ella |
| Laptops Lenovo Legion con luz por tecla (048d:c9xx) | Brillo de las luces y luces del logo |
| Teclados VIA, y Akko con receptor de 2,4 GHz (3151:4011) | Luces; batería en los Akko |
| Luces compatibles con Iluminación dinámica de Windows (HID LampArray) | Color |

[Qué admite cada marca](docs/DISPOSITIVOS.md) · [Protocolos y equipos populares](docs/PROTOCOLOS.md)

</details>

**Botones:** el clic de la rueda, los botones laterales, las teclas de función o las de música pueden hacer otra tarea, como silenciar el micrófono, cambiar de modo o abrir una app. Una pulsación hace una sola acción, no hay macros y dentro de los juegos todo vuelve a la normalidad.

**Añade tu equipo:** sus funciones son un pequeño archivo de texto, sin compilar código. [Cómo escribirlo](docs/DISPOSITIVOS.md). Dubhub también reconoce por su nombre más de 250 modelos populares, aunque eso no significa que tengan controles adicionales.

## Cómo instalarlo

Hay dos ediciones de la misma app. Instala solo una.

| | [Microsoft Store](https://apps.microsoft.com/detail/9PNQ34C44TGX) | [GitHub](https://github.com/Dubbxd/dubhub/releases) |
|---|---|---|
| Instalación | Firmada por Microsoft | Windows puede mostrar un aviso |
| Versiones nuevas | Después, cuando Microsoft las aprueba | Primero |
| Voz procesada en Discord u OBS y ecualizador de lo que escuchas | No incluidos | Incluidos, opcionales |
| Elegir el micrófono y la salida principales | En Windows | Dentro de Dubhub |

**Desde la Store:** abre [Dubhub en Microsoft Store](https://apps.microsoft.com/detail/9PNQ34C44TGX) y elige **Obtener**. La Store la mantiene al día.

**Desde GitHub:**

1. Descarga `Dubhub-Instalar.exe` de la versión más reciente en [Releases](https://github.com/Dubbxd/dubhub/releases).
2. Ábrelo. Se instala solo para tu usuario y no pide permiso de administrador.
3. Dubhub queda junto al reloj y **se actualiza solo**, conservando tus ajustes.

> **El instalador de GitHub aún no está firmado.** Windows puede mostrar «Windows protegió su PC». Descárgalo solo de este repositorio; luego elige **Más información → Ejecutar de todas formas**. Si tienes Smart App Control activado, Windows puede bloquearlo.

Necesita Windows 10 u 11 de 64 bits. Es una beta que se ha probado en pocas PC ([cómo se numeran las versiones](docs/VERSIONES.md)). Para quitarla, usa **Configuración → Aplicaciones**.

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

Dubhub no lleva telemetría ni envía datos de tu equipo por su cuenta. La [política de datos](PRIVACIDAD.md) lo explica completo.

- **Reportes:** solo se envían si tú quieres. Llevan lo que escribas, tu versión de Dubhub y de Windows y, si no lo desmarcas, los modelos y canales de tus equipos. No se guarda tu dirección IP. En las versiones sin servidor configurado, el botón abre GitHub.
- **Actualizaciones:** si usaste el instalador, pregunta a GitHub si hay una versión nueva al abrir la ventana (como mucho cada 10 minutos) y una vez al día. Comprueba su firma antes de instalarla. La edición de Microsoft Store se lo pregunta a la Store. Puede avisarte con una notificación de Windows. Se configura en **Ajustes → General**.
- **Fotos:** descarga una sola vez la foto de cada modelo que reconoce. Se apaga en el mismo lugar.
- **Micrófono:** con la ventana abierta lo escucha para mostrar tu nivel. Solo guarda sonido, en memoria, cuando pulsas «Probar mi voz».
- **Tus archivos:** los ajustes se guardan en `config.txt`, junto al programa. El informe de tus equipos solo se crea si lo pides y tú decides si lo compartes.

## Colabora

Se agradecen avisos de fallos, equipos nuevos y traducciones. Empieza por [CONTRIBUTING.md](CONTRIBUTING.md), que está en inglés y español.

## Apoya a Dubhub

Dubhub es gratis y todas sus funciones lo seguirán siendo. Si te sirve, puedes [invitarme una cerveza](https://buymeacoffee.com/dogtechmxy): ayuda a mantener el servidor y a conseguir equipos para probar.

## Licencia

Copyright © 2026 Dubbxd y quienes colaboran en Dubhub.

[GPL-3.0](LICENSE), solo versión 3. Puedes usar, cambiar y compartir Dubhub; si distribuyes una versión modificada, debes compartir su código con la misma licencia. Se ofrece sin ninguna garantía. Las partes de terceros conservan la suya: mira [THIRD-PARTY.md](THIRD-PARTY.md).

Los nombres de productos y marcas son de sus dueños. Dubhub no está afiliado a ellos ni cuenta con su respaldo.
