<p align="center"><img src="docs/banner-en.jpg" alt="dubhub. Your whole setup. One hub." width="100%"></p>

<p align="center"><b>English</b> · <a href="README.es.md">Español</a></p>

**Dubhub** is a small, native Windows app that detects your microphone, headset, camera, monitor, mouse and keyboard, and lets you adjust them from one place. It lives in the system tray. No account and no browser engine.

> **Early version.** The interface is in Spanish only for now; [an English translation is welcome](CONTRIBUTING.md). Read [Safety](#safety) before turning on the voice filter or the equalizer.

<p align="center"><img src="docs/captura.png" alt="Dubhub home screen" width="820"></p>

<p align="center"><img src="docs/microfono.png" alt="Microphone screen" width="405"> <img src="docs/teclado.png" alt="Keyboard screen" width="405"></p>

## What it does

- **Microphone:** level, mute, voice profiles, equalizer and AI noise reduction ([RNNoise](https://github.com/xiph/rnnoise)), all processed on your PC.
- **Sound:** volume per device and per app, optional equalizer, a "you are muted" warning and push to talk.
- **Camera:** brightness, contrast and other controls your camera offers, with a live preview.
- **Monitor:** brightness, contrast, input and refresh rate through DDC/CI, plus a day/night schedule.
- **Mouse and keyboard:** settings for some Logitech and Wooting models; Windows typing speed for any keyboard.
- **Colors:** soft palettes or your own two or three colors, also matched to the lights on your gear, in light and dark.
- **Laptop:** battery and its wear, screen brightness and speakers on a single page.
- **Home screen:** choose which devices appear, in what order and which one is shown large.
- **Automatic modes:** switches profile when you open a game, Discord or OBS.

## Supported devices

Anything that uses standard Windows audio, camera or DDC/CI controls works to some degree. These have extra support:

| Device | What is supported | Status |
|---|---|---|
| Blue Yeti | Level, mute, voice filter | Tested |
| Game Factor WG400 camera | Image controls and preview | Tested |
| ZOWIE XL and Lenovo T2424p monitors | DDC/CI controls | Tested, except switching inputs |
| ROG Cetra SpeedNova | Battery, modes and lighting | Tested |
| AirPods 4 | Sound quality, volume, balance, battery of each piece, pause when removed | Tested |
| Wooting Two HE | Actuation, rapid trigger and lighting | Tested |
| Logitech G Pro X Superlight 2 | DPI and polling rate | Tested |
| Other Logitech HID++ mice, keyboards and headsets | DPI, polling rate, battery, sidetone and lighting, as each device reports | Documented |
| Razer mice and keyboards (195 USB IDs) | DPI, polling rate, battery and lighting, depending on the model | Documented |
| SteelSeries Arctis headsets; Aerox, Rival, Sensei 310 and Prime mice | Battery, sidetone, DPI, polling rate and lighting, depending on the model | Documented |
| HyperX Cloud II Wireless, Alpha Wireless, III and III S; QuadCast S and DuoCast | Battery, sidetone or lighting, depending on the model | Documented |
| Corsair Void, HS70, HS80 Max and Virtuoso headsets | Battery | Documented |
| ASUS ROG and TUF mice (24 USB IDs) | DPI and polling rate | Documented |
| ASUS motherboards with AURA (0b05:19af, 0b05:1939) | Light effect and color, including ARGB headers | Detection tested on 19af; lighting documented |
| Razer BlackShark V3, V3 Pro and V2 HyperSpeed | Battery, sound preset, sidetone, auto-off; ANC and game/chat mix on the Pro | Documented |
| Logitech G Pro X 2, G Pro X 3, G522, G325 and Astro A20 X | Battery; sidetone, auto-off, equalizer and lights depending on the model | Documented |
| Astro A50 (Gen 4 and Gen 5), Audeze Maxwell, Sony INZONE and PULSE 3D | Battery | Documented |
| Astro A30 | Battery, equalizer, game/chat mix, sidetone, noise gate | Documented |
| VIA keyboards, and Akko with a 2.4 GHz receiver (3151:4011) | Lighting; battery on Akko | Documented |
| Lights that support Windows Dynamic Lighting (HID LampArray) | Color | Documented |

**Buttons:** give the wheel click, side buttons, function keys or media keys another job, such as muting your mic, switching modes or opening an app. One press does one action, there are no macros, and everything goes back to normal inside games.

**Documented** means an open source project publishes the commands for that exact model or family, but nobody has confirmed them in Dubhub on real hardware yet. The app says so on the device page. [What each brand supports](docs/DISPOSITIVOS.md#english) · [Protocols and popular devices](docs/PROTOCOLOS.md#english).

**Add your own device:** its features are one small text file, with no code to compile. Dubhub opens only the file of what you have connected. [How to write one](docs/DISPOSITIVOS.md#english).

It also recognizes the names of more than 250 popular models. Being recognized does not mean having extra controls.

## Install it

Download `Dubhub-Instalar.exe` (about 8 MB) from [Releases](https://github.com/Dubbxd/dubhub/releases). It is a beta ([version numbers](docs/VERSIONES.md#english)): it has only been tested on one PC so far.

- It needs 64-bit Windows 10 or 11. It installs for your user only and does not ask for administrator permission.
- It is not signed yet, so Windows may show "Windows protected your PC". Download it only from this repository; then choose **More info → Run anyway**. If Smart App Control is on, Windows may block it.
- To update, run the new installer: your settings and devices are kept. To remove it, use **Settings → Apps**.

## Build it

You need Windows 10 or 11 (64-bit) and [MinGW-w64](https://winlibs.com/) (g++) in your `PATH`.

```powershell
.\compilar.cmd
.\probar.cmd
```

The first command creates `Dubhub.exe` and `filtro\DubhuvFiltro.dll`. The second runs the voice engine and filter tests. Keep the `filtro` folder next to the program. With [NSIS 3](https://nsis.sourceforge.io/) in your `PATH`, `.\instalador.cmd` creates the installer.

## Safety

- **The voice filter is optional and off by default.** To let Discord or OBS hear your processed voice, it installs an audio component inside Windows. It asks for administrator permission.
- **The equalizer for what you hear is optional too.** It uses the same component on the output you choose and replaces Windows sound enhancements there. It records and sends nothing.
- **That component is not signed.** For Windows to load it, Dubhub turns off protected audio (`DisableProtectedAudioDG`) for the whole PC. This lets other unsigned audio components load too, and some protected content may not play.
- Removing both restores the previous values. Everything else in the app works without them.
- Device settings are written to your hardware. Before changing a Wooting keyboard, Dubhub saves a copy of its settings in `teclado-original.txt`.

## Privacy

Dubhub has no telemetry and never sends data about your device on its own. If you send a report from the app, it goes to the Dubhub database with what you write, your Dubhub and Windows versions and, unless you untick it, your device models and channels; your IP address is not stored. See the [data policy](PRIVACIDAD.md#dubhub-data-policy). In builds without a server set, the button opens GitHub. If you used the installer, it asks GitHub for a new version once a day, checks its signature and updates while you are not using it; turn it off in Ajustes (Settings), General. It also downloads the picture of each model it recognizes, once; turn it off in the same place. It only opens a web page when you ask. While its window is open it listens to the microphone to show your level; it only keeps audio, in memory, when you press "Probar mi voz" (Test my voice). The device report is only created when you ask for it, stays on your PC, and you decide whether to share it. Your settings are stored in `config.txt`, next to the program.

## Contribute

Bug reports, new devices and translations are welcome. Start with [CONTRIBUTING.md](CONTRIBUTING.md).

## License

Copyright © 2026 Dubbxd and Dubhub contributors.

[GPL-3.0](LICENSE), version 3 only. You can use, change and share Dubhub; if you distribute a modified version, you must share its source code under the same license. It comes with no warranty. Third-party parts keep their own licenses: see [THIRD-PARTY.md](THIRD-PARTY.md).

Product names and trademarks belong to their owners. Dubhub is not affiliated with or endorsed by any of them.
