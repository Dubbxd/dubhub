# Third-party parts · Partes de terceros

## Included · Incluidas

| Part | Where | License |
|---|---|---|
| [RNNoise 0.2](https://github.com/xiph/rnnoise) | `src/rnnoise/` | BSD-3-Clause, [text](src/rnnoise/COPYING) |
| [Figtree](https://github.com/erikdkennedy/figtree) | `src/res/f400.ttf`, `f600.ttf`, `f700.ttf` | SIL OFL 1.1, [text](src/res/OFL.txt) |

## Installer · Instalador

The installer is made with [NSIS](https://nsis.sourceforge.io/) (zlib/libpng license; its LZMA module is CPL 1.0 with an exception for installers).

## Protocol and method references · Referencias de protocolos y métodos

| Project | Used for | License |
|---|---|---|
| [wooting-rgb-sdk](https://github.com/WootingKb/wooting-rgb-sdk) | Wooting lighting protocol | MPL-2.0 |
| [omni](https://github.com/FujiwaraChoki/omni) | Wooting settings protocol | MIT, © 2026 Sami Hindi |
| [Hubless](https://github.com/Ynnad242/hubless) | Wooting settings and trigger model | MIT, © 2026 The Hubless contributors |
| [omarchy-rog-cetra-control](https://github.com/PavelLizunov/omarchy-rog-cetra-control) | ROG Cetra commands | MIT, © 2026 Pavel L |
| [OpenRazer](https://github.com/openrazer/openrazer) | Razer protocol and the per-model table in `src/razer.txt`, generated from its source; BlackShark headset messages from pull requests 2794 and 2974, no code copied | GPL-2.0-or-later |
| [OpenRGB](https://gitlab.com/CalcProgrammer1/OpenRGB) | HyperX microphone and ASUS AURA lighting protocols; NZXT Function 2 messages read from the USB capture in issue 5593; EVision keyboard messages | GPL-2.0-or-later |
| [rgb_keyboard](https://github.com/dokutan/rgb_keyboard) | Second source for the EVision keyboard messages (brightness, color and session order) | GPL-3.0 |
| [PeriHub](https://github.com/hex-dump/perihub) | Documentation of how EVision keyboards report their lighting | MIT |
| [CAPod](https://github.com/d4rken-org/capod) | Bluetooth model numbers of AirPods and Beats, and the meaning of the bytes AirPods broadcast, as facts; no code copied | GPL-3.0 |
| [Solaar](https://github.com/pwr-Solaar/Solaar) | Logitech HID++ features and onboard profile format | GPL-2.0-or-later |
| [sharkfin](https://github.com/dniminenn/sharkfin) | Akko/MonsGeek receiver protocol, screen clock, picture, per-key color and side light commands, and list of boards with swapped color flags | GPL-3.0 |
| [astro-a30-port](https://github.com/Dougsty/astro-a30-port) | Astro A30 protocol, used as documentation only; no code copied | No license stated |
| [HeadsetControl](https://github.com/Sapd/HeadsetControl) | SteelSeries, HyperX and Corsair headset commands in `dispositivos/`, the Logitech Centurion protocol and its equalizer presets | GPL-3.0 |
| [cloud3s-web-control](https://github.com/Tomlacko/cloud3s-web-control) | HyperX Cloud III S commands in `dispositivos/` | Unlicense |
| [Lenovo Legion Toolkit](https://github.com/BartoszCichecki/LenovoLegionToolkit) | Lenovo Legion keyboard brightness and logo light commands | GPL-3.0 |
| [PriTools](https://github.com/chausner/PriTools) | Description of the Windows resource index format used by `instalador/indice.cs`; no code copied | Apache-2.0 |
| [rivalcfg](https://github.com/flozz/rivalcfg) | SteelSeries mouse commands in `dispositivos/` | WTFPL |
| [libratbag](https://github.com/libratbag/libratbag) | ASUS mouse protocol | MIT, © 2015-2017 Red Hat, Inc., © 2015 David Herrmann |
| [QMK](https://github.com/qmk/qmk_firmware) | VIA lighting protocol | GPL-2.0-or-later |

## MIT License text (omni, Hubless, omarchy-rog-cetra-control, libratbag)

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

