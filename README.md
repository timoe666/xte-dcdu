# XTE-DCDU – A320 DCDU display for MSFS 2024 (Fenix) and X-Plane 12 (ToLiss)

**[Deutsch](README.de.md)** · Hardware / 3D print: **[MakerWorld](https://makerworld.com/models/3809097-a320-dcdu-panel-with-working-buttons-esp32-s3)**

A real DCDU for the home cockpit. A 3.5″ touch display (Guition JC3248W535C, ESP32-S3) shows
the aircraft's DCDU over Wi-Fi. Its buttons and touch zones work the DCDU in the sim, so
CPDLC with BeyondATC can be flown from the panel.

![DCDU in the cockpit](docs/img/dcdu-cpdlc.jpg)

```
MSFS 2024 + Fenix A320 ─► GlassOut ─► DCDU-Bridge.exe ──Wi-Fi──► display
                                         ▲                         │
                                         └── SimConnect (L:vars) ◄─┘ buttons / touch
```

## Quick start (MSFS 2024 + Fenix A320)

**You need:** the display (see MakerWorld), a USB-C data cable, Chrome or Edge,
[GlassOut](https://glassout.flyingart.dev) (payware) and the free MSFS SDK (for the buttons).

### 0. Wiring the buttons
<img src="docs/img/wiring.png" width="760">

Every button is a momentary push button (normally open) between its IO pin and **GND**; the
firmware uses the internal pull-ups, so no resistors are needed. The buttons are optional:
the touch zones on the screen do the same as the eight P2 buttons.

| Connector · pin | GPIO | DCDU key |
|---|---|---|
| P2 · 1 | IO5  | PGE − |
| P2 · 2 | IO6  | PGE + |
| P2 · 3 | IO7  | right key, upper (LSK1R) |
| P2 · 4 | IO15 | right key, lower (LSK2R) |
| P2 · 5 | IO16 | left key, lower (LSK2L) |
| P2 · 6 | IO46 | left key, upper (LSK1L) |
| P2 · 7 | IO9  | MSG + |
| P2 · 8 | IO14 | MSG − |
| P3 | IO18 | BRT (brighter, works on the display itself) |
| P3 | IO17 | DIM (darker, works on the display itself) |
| P3 | GND  | common GND for all buttons (the metal tabs of P2 are GND too) |
| P3 | 3V3  | **leave free** – never connect a button here |

P2 is an 8-pin, P3 a 4-pin JST 1.25 mm connector. The pin labels are printed on the board, but you only
see them after opening the display housing – go by those labels. PRINT has no function in the sim.

<img src="docs/img/p3-connector.jpg" width="420" alt="P3 on the board: GND, 3V3, IO17, IO18">

*P3 on the board: GND (black, common ground), 3V3 free, IO17 (DIM), IO18 (BRT).*

### 1. Flash the display (2 minutes, no tools)
1. Connect the display to the PC by USB-C.
2. Open **https://timoe666.github.io/xte-dcdu/** in Chrome or Edge and click **Install**.
3. When it is done the page asks for your **Wi-Fi**: pick it, enter the password, done.
   The display now shows *“Waiting for the PC bridge…”*.

   <img src="docs/img/flash-complete.png" width="420">

> No Wi-Fi prompt? The display opens its own network **XTE-DCDU-Setup**. Join it with your
> phone and choose your home Wi-Fi there. To change Wi-Fi later, keep a finger on the
> screen for 3 s while powering on.

### 2. Set up GlassOut
In GlassOut, create a **fragment** of the captain's half of the Fenix `dcdu` panel and name
it **`CPT DCDU`**. Run GlassOut as administrator.

### 3. Start the bridge
1. Download **`XTE-DCDU-Bridge-x.y.z.zip`** from
   [Releases](https://github.com/timoe666/xte-dcdu/releases/latest), unzip it anywhere and
   start **`DCDU-Bridge.exe`**.
2. Three status lamps show what is working:

   | Lamp | Green | If it is not green |
   |---|---|---|
   | GlassOut | DCDU picture arrives | start GlassOut / load a flight / choose the fragment in the list |
   | Simulator | SimConnect connected | **red** = SimConnect.dll missing, see below; **yellow** = MSFS not running |
   | Display | connected | it is found automatically; check that it is powered and on the same network |

   <img src="docs/img/bridge-green.png" width="420">

3. Tick **Start with Windows** if you like. The bridge then waits in the tray.

### SimConnect.dll (for the buttons)
Microsoft does not clearly allow passing SimConnect.dll on, so it is **not included**. The
bridge finds it automatically once the free **MSFS SDK** is installed:
MSFS 2024 → *Options → General → Developers → Developer Mode* on → in the developer menu
*Help → SDK Installer* → install. (Or click **Choose file…** in the bridge and point it at any
`SimConnect.dll` you already have, e.g. from another add-on.) The picture works without it.

## X-Plane 12 (ToLiss A320)
The X-Plane plugin from the original project is included: `XTE-DCDU-XPlane-Plugin-x.y.z.zip`
→ unzip into `X-Plane 12/Resources/plugins/`, copy `xte-dcdu.cfg.example` to `xte-dcdu.cfg` and
set `esp32_host` to the display's IP (shown on its screen). Details:
[docs/UPSTREAM-README.md](docs/UPSTREAM-README.md).

## For developers
| Folder | What | Build |
|---|---|---|
| `firmware/` | ESP32-S3 firmware (PlatformIO) | `pio run -e jc3248w535` → `.pio/build/jc3248w535/xte-dcdu-full.bin` (flash at 0x0) |
| `bridge/` | MSFS bridge, C++20 / CMake / MSVC | `cmake -S bridge -B bridge/build -A x64 && cmake --build bridge/build --config Release` – **no MSFS SDK needed** |
| `plugin/` | X-Plane 12 plugin | see `docs/UPSTREAM-README.md` |
| `docs/` | browser flasher (GitHub Pages) | published by the workflow |

A tag `v1.2.3` builds everything (GitHub Actions) and publishes the release and the
flasher page.

Network: the bridge finds the display by UDP broadcast on port **4712** (answer:
`XTE-DCDU! name=… id=… port=4711 fw=… busy=…`) and falls back to `xte-dcdu.local` (mDNS).
Picture and buttons use TCP port **4711**.

## Credits & license
Based on [rodavrow/plugin-xte-dcdu](https://github.com/rodavrow/plugin-xte-dcdu) (GPL-3.0).
Frame: remix of the designs by Julian_3D_UK / JimmyB-UK (CC BY-SA 4.0, see MakerWorld).
This software: **GPL-3.0-or-later**, see [LICENSE](LICENSE) and [COPYRIGHT](COPYRIGHT).
Airbus, A320, Fenix, ToLiss, GlassOut, BeyondATC, Microsoft Flight Simulator and X-Plane are
trademarks of their owners. This is a private, non-commercial hobby project, not affiliated with
or endorsed by any of them. For flight simulation only - not for real aviation.
Privacy: [PRIVACY](PRIVACY). No warranty (see the license).
