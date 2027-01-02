<p align="center"><img src="docs/banner-en.jpg" alt="dubhub. Your whole setup. One hub." width="100%"></p>

<p align="center"><b>English</b> · <a href="README.es.md">Español</a></p>

<p align="center"><b>Dubhub</b> is a small, native Windows app that detects your microphone, headset, camera, monitor, mouse and keyboard, and lets you adjust them from one place.</p>

<p align="center"><a href="https://github.com/Dubbxd/dubhub/releases"><img src="docs/download.png" alt="Download for Windows" height="48"></a> &nbsp; <a href="https://apps.microsoft.com/detail/9PNQ34C44TGX"><img src="https://get.microsoft.com/images/en-us%20dark.svg" alt="Get it from Microsoft" height="48"></a></p>

<p align="center">Free and open source · Windows 10 and 11 · About 8 MB · No account<br><sub>This is a beta, in Spanish only for now. <a href="#install-it">Which download should I choose?</a></sub></p>

<p align="center"><picture><source media="(prefers-color-scheme: dark)" srcset="docs/captura-oscura.webp"><img src="docs/captura.webp" alt="Dubhub home screen, with the microphone shown large and the other devices below" width="100%"></picture></p>

## What it does

<table>
  <tr>
    <td width="33%" valign="top"><b>Microphone</b><br>Level, mute, voice profiles, equalizer and AI noise reduction (<a href="https://github.com/xiph/rnnoise">RNNoise</a>), on your PC.</td>
    <td width="33%" valign="top"><b>Sound</b><br>Volume per device and per app, optional equalizer, a "you are muted" warning and push to talk.</td>
    <td width="33%" valign="top"><b>Camera</b><br>Brightness, contrast and whatever else your camera offers, with a live preview.</td>
  </tr>
  <tr>
    <td width="33%" valign="top"><b>Monitor</b><br>Brightness, contrast, input and refresh rate, plus a day and night schedule.</td>
    <td width="33%" valign="top"><b>Mouse and keyboard</b><br>DPI, lights and keys depending on the model. Extra buttons can do another job.</td>
    <td width="33%" valign="top"><b>Colors</b><br>Soft palettes or your own colors, matched to the lights on your gear.</td>
  </tr>
  <tr>
    <td width="33%" valign="top"><b>Laptop</b><br>Battery and its wear, screen brightness and speakers on a single page.</td>
    <td width="33%" valign="top"><b>Automatic modes</b><br>Switches profile when you open a game, Discord or OBS.</td>
    <td width="33%" valign="top"><b>Help at hand</b><br>Press <b>?</b> or F1 to report a problem or send us your device details.</td>
  </tr>
</table>

The voice filter and the equalizer are optional and change a Windows audio setting: read [Safety](#safety) before turning them on.

<p align="center"><picture><source media="(prefers-color-scheme: dark)" srcset="docs/microfono-oscuro.webp"><img src="docs/microfono.webp" alt="Microphone screen: level, mute and voice profiles" width="49%"></picture> <picture><source media="(prefers-color-scheme: dark)" srcset="docs/teclado-oscuro.webp"><img src="docs/teclado.webp" alt="Keyboard screen: profiles and actuation point" width="49%"></picture></p>

## Supported devices

Anything that uses standard Windows audio, camera or monitor (DDC/CI) controls works to some degree. These have extra features and were **tested on real hardware**:

| Device | What is supported |
|---|---|
| Blue Yeti | Level, mute, voice filter |
| Game Factor WG400 camera | Image controls and preview |
| ZOWIE XL and Lenovo T2424p monitors | DDC/CI controls, except switching inputs, still to be tested |
| ROG Cetra SpeedNova | Battery, modes and lighting |
| AirPods 4 | Sound quality, volume, balance, battery of each piece, pause when removed |
| Wooting Two HE | Actuation, rapid trigger and lighting |
| Logitech G Pro X Superlight 2 | DPI and polling rate |

<details>
<summary><b>See documented devices, not tested yet</b> (Logitech, Razer, SteelSeries, HyperX, Corsair, ASUS, Astro, NZXT and more)</summary>

<br>

**Documented** means an open source project publishes the commands for that exact model or family, but nobody has confirmed them in Dubhub on real hardware yet. The app says so on the device page.

| Device | What is supported |
|---|---|
| Other Logitech HID++ mice, keyboards and headsets | DPI, polling rate, battery, sidetone and lighting, as each device reports; two or three colors at once if its lights allow it |
| Razer mice and keyboards (195 USB IDs) | DPI, polling rate, battery and lighting, depending on the model |
| SteelSeries Arctis headsets; Aerox, Rival, Sensei 310 and Prime mice | Battery, sidetone, DPI, polling rate and lighting, depending on the model |
| HyperX Cloud II Wireless, Alpha Wireless, III and III S; QuadCast S and DuoCast | Battery, sidetone or lighting, depending on the model |
| Corsair Void, HS70, HS80 Max and Virtuoso headsets | Battery |
| ASUS ROG and TUF mice (24 USB IDs) | DPI and polling rate |
| ASUS motherboards with AURA (0b05:19af, 0b05:1939) | Light effect and color, including ARGB headers. Detection was tested on 19af |
| Razer BlackShark V3, V3 Pro and V2 HyperSpeed | Battery, sound preset, sidetone, auto-off; ANC and game/chat mix on the Pro |
| Logitech G Pro X 2, G Pro X 3, G522, G325 and Astro A20 X | Battery; sidetone, auto-off, equalizer and lights depending on the model |
| Astro A50 (Gen 4 and Gen 5), Audeze Maxwell, Sony INZONE and PULSE 3D | Battery |
| Astro A30 | Battery, equalizer, game/chat mix, sidetone, noise gate |
| NZXT Function 2 keyboard | Light color and brightness |
| Redragon and other keyboards with an EVision chip ("RGB Keyboard", 320F) | Light effects, color, brightness and speed |
| Akko 5098B with its cable | A color for each key, side lights, effects and their direction, screen clock, and your own picture on the screen |
| Lenovo Legion laptops with per-key lighting (048d:c9xx) | Light brightness and logo lights |
| VIA keyboards, and Akko with a 2.4 GHz receiver (3151:4011) | Lighting; battery on Akko |
| Lights that support Windows Dynamic Lighting (HID LampArray) | Color |

[What each brand supports](docs/DISPOSITIVOS.md#english) · [Protocols and popular devices](docs/PROTOCOLOS.md#english)

</details>

**Buttons:** give the wheel click, side buttons, function keys or media keys another job, such as muting your mic, switching modes or opening an app. One press does one action, there are no macros, and everything goes back to normal inside games.

**Add your own device:** its features are one small text file, with no code to compile. [How to write one](docs/DISPOSITIVOS.md#english). Dubhub also recognizes the names of more than 250 popular models, which does not mean they have extra controls.

## Install it

There are two editions of the same app. Install only one of them.

| | [Microsoft Store](https://apps.microsoft.com/detail/9PNQ34C44TGX) | [GitHub](https://github.com/Dubbxd/dubhub/releases) |
|---|---|---|
| Installing | Signed by Microsoft | Windows may show a warning |
| New versions | Later, once Microsoft approves them | First |
| Processed voice in Discord or OBS, and the equalizer for what you hear | Not included | Included, optional |
| Choosing the main microphone and output | In Windows settings | Inside Dubhub |

**From the Store:** open [Dubhub in Microsoft Store](https://apps.microsoft.com/detail/9PNQ34C44TGX) and choose **Get**. The Store keeps it up to date.

**From GitHub:**

1. Download `Dubhub-Instalar.exe` from the newest version in [Releases](https://github.com/Dubbxd/dubhub/releases).
2. Open it. It installs for your user only and does not ask for administrator permission.
3. Dubhub lives in the system tray and **updates itself**, keeping your settings.

> **The GitHub installer is not signed yet.** Windows may show "Windows protected your PC". Download it only from this repository; then choose **More info → Run anyway**. If Smart App Control is on, Windows may block it.

It needs 64-bit Windows 10 or 11. It is a beta tested on only a few PCs, and the interface is in Spanish for now ([version numbers](docs/VERSIONES.md#english), [help translate it](CONTRIBUTING.md)). To remove it, use **Settings → Apps**.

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

Dubhub has no telemetry and never sends data about your device on its own. The [data policy](PRIVACIDAD.md#dubhub-data-policy) has the full details.

- **Reports:** only sent if you choose to. They include what you write, your Dubhub and Windows versions and, unless you untick it, your device models and channels. Your IP address is not stored. In builds without a server set, the button opens GitHub.
- **Updates:** if you used the installer, it asks GitHub for a new version when you open the window (at most every 10 minutes) and once a day. It checks the signature before installing. The Microsoft Store edition asks the Store instead. It can tell you with a Windows notification. Configure it in **Ajustes → General** (Settings).
- **Pictures:** it downloads the picture of each model it recognizes, once. Turn it off in the same place.
- **Microphone:** while the window is open it listens to show your level. It only keeps audio, in memory, when you press "Probar mi voz" (Test my voice).
- **Your files:** settings are stored in `config.txt`, next to the program. The device report is only created when you ask for it, and you decide whether to share it.

## Contribute

Bug reports, new devices and translations are welcome. Start with [CONTRIBUTING.md](CONTRIBUTING.md).

## Support Dubhub

Dubhub is free, and every feature stays free. If it helps you, you can [buy me a beer](https://buymeacoffee.com/dogtechmxy): it helps keep the server running and get devices to test.

## License

Copyright © 2026 Dubbxd and Dubhub contributors.

[GPL-3.0](LICENSE), version 3 only. You can use, change and share Dubhub; if you distribute a modified version, you must share its source code under the same license. It comes with no warranty. Third-party parts keep their own licenses: see [THIRD-PARTY.md](THIRD-PARTY.md).

Product names and trademarks belong to their owners. Dubhub is not affiliated with or endorsed by any of them.
