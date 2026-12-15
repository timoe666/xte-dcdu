# XTE-DCDU – A320-DCDU-Display für MSFS 2024 (Fenix) und X-Plane 12 (ToLiss)

**[English](README.md)** · Hardware / 3D-Druck: **[MakerWorld](https://makerworld.com/de/models/3809097-a320-dcdu-panel-with-working-buttons-esp32-s3)**

Ein echtes DCDU fürs Homecockpit. Ein 3,5″-Touchdisplay (Guition JC3248W535C, ESP32-S3) zeigt
das DCDU des Flugzeugs per WLAN. Tasten und Touch-Zonen bedienen das DCDU im Sim, damit lässt
sich CPDLC mit BeyondATC direkt am Panel fliegen.

![DCDU in the cockpit](docs/img/dcdu-cpdlc.jpg)

```
MSFS 2024 + Fenix A320 ─► GlassOut ─► DCDU-Bridge.exe ──WLAN──► Display
                                         ▲                        │
                                         └── SimConnect (L:Vars) ◄┘ Tasten / Touch
```

## Schnellstart (MSFS 2024 + Fenix A320)

**Du brauchst:** das Display (siehe MakerWorld), ein USB-C-Datenkabel, Chrome oder Edge,
[GlassOut](https://glassout.flyingart.dev) (kostenpflichtig) und das kostenlose MSFS SDK (für die Tasten).

### 0. Tasten verkabeln
<img src="docs/img/wiring.png" width="760">

Jede Taste ist ein Taster (Schließer) zwischen ihrem IO-Pin und **GND**. Die Firmware nutzt
die internen Pull-ups, Widerstände sind nicht nötig. Die Tasten sind optional: Die Touch-Zonen
auf dem Display machen dasselbe wie die acht Tasten an P2.

| Stecker · Pin | GPIO | DCDU-Taste |
|---|---|---|
| P2 · 1 | IO5  | PGE − |
| P2 · 2 | IO6  | PGE + |
| P2 · 3 | IO7  | rechte Taste oben (LSK1R) |
| P2 · 4 | IO15 | rechte Taste unten (LSK2R) |
| P2 · 5 | IO16 | linke Taste unten (LSK2L) |
| P2 · 6 | IO46 | linke Taste oben (LSK1L) |
| P2 · 7 | IO9  | MSG + |
| P2 · 8 | IO14 | MSG − |
| P3 | IO18 | BRT (heller, wirkt direkt im Display) |
| P3 | IO17 | DIM (dunkler, wirkt direkt im Display) |
| P3 | GND  | gemeinsame Masse aller Tasten (die Metall-Laschen von P2 sind auch GND) |
| P3 | 3V3  | **frei lassen** – hier nie eine Taste anschließen |

P2 ist ein 8-poliger, P3 ein 4-poliger JST-1,25-mm-Stecker. Die Pin-Beschriftung ist auf der Platine
aufgedruckt, aber erst sichtbar, wenn man das Gehäuse des Displays öffnet – nach dieser Beschriftung richten.
PRINT hat im Sim keine Funktion.

<img src="docs/img/p3-connector.jpg" width="420" alt="P3 auf der Platine: GND, 3V3, IO17, IO18">

*P3 auf der Platine: GND (schwarz, gemeinsame Masse), 3V3 frei, IO17 (DIM), IO18 (BRT).*

### 1. Display flashen (2 Minuten, ohne Werkzeuge)
1. Display per USB-C mit dem PC verbinden.
2. **https://timoe666.github.io/xte-dcdu/** in Chrome oder Edge öffnen und **Installieren** klicken.
3. Danach fragt die Seite nach dem **WLAN**: Netz wählen, Passwort eingeben, fertig.
   Das Display zeigt jetzt *„Waiting for the PC bridge…“*.

   <img src="docs/img/flash-complete.png" width="420">

> Keine WLAN-Abfrage? Dann öffnet das Display ein eigenes WLAN **XTE-DCDU-Setup**. Mit dem Handy
> verbinden und dort das Heim-WLAN wählen. WLAN später ändern: beim Einschalten 3 s einen Finger
> aufs Display legen.

### 2. GlassOut einrichten
In GlassOut ein **Fragment** von der Kapitänshälfte des Fenix-Panels `dcdu` anlegen und es
**`CPT DCDU`** nennen. GlassOut als Administrator starten.

### 3. Bridge starten
1. **`XTE-DCDU-Bridge-x.y.z.zip`** unter
   [Releases](https://github.com/timoe666/xte-dcdu/releases/latest) herunterladen, irgendwohin
   entpacken und **`DCDU-Bridge.exe`** starten.
2. Drei Lämpchen zeigen, was läuft:

   | Lämpchen | Grün | Wenn nicht grün |
   |---|---|---|
   | GlassOut | DCDU-Bild kommt an | GlassOut starten, Flug laden, Fragment in der Liste wählen |
   | Simulator | SimConnect verbunden | **rot** = SimConnect.dll fehlt, siehe unten; **gelb** = MSFS läuft nicht |
   | Display | verbunden | wird automatisch gefunden; eingeschaltet und im selben Netz? |

   <img src="docs/img/bridge-green.png" width="420">

3. Auf Wunsch **Mit Windows starten** anhaken. Die Bridge wartet dann im Infobereich.

### SimConnect.dll (für die Tasten)
Microsoft erlaubt die Weitergabe der SimConnect.dll nicht eindeutig, deshalb ist sie **nicht
dabei**. Die Bridge findet sie automatisch, sobald das kostenlose **MSFS SDK** installiert ist:
MSFS 2024 → *Optionen → Allgemein → Entwickler → Entwicklermodus* an → im Entwicklermenü
*Help → SDK Installer* → installieren. Oder in der Bridge **Datei wählen…** klicken und eine
vorhandene `SimConnect.dll` auswählen, etwa von einem anderen Add-on. Das Bild geht auch ohne DLL.

## X-Plane 12 (ToLiss A320)
Das X-Plane-Plugin des Originalprojekts ist dabei: `XTE-DCDU-XPlane-Plugin-x.y.z.zip` →
nach `X-Plane 12/Resources/plugins/` entpacken, `xte-dcdu.cfg.example` nach `xte-dcdu.cfg`
kopieren und `esp32_host` auf die IP des Displays setzen (steht auf dem Display).
Details: [docs/UPSTREAM-README.md](docs/UPSTREAM-README.md).

## Lizenz
Basiert auf [rodavrow/plugin-xte-dcdu](https://github.com/rodavrow/plugin-xte-dcdu) (GPL-3.0).
Rahmen: Remix der Designs von Julian_3D_UK / JimmyB-UK (CC BY-SA 4.0, siehe MakerWorld).
Diese Software: **GPL-3.0-or-later**, siehe [LICENSE](LICENSE) und [COPYRIGHT](COPYRIGHT).
Airbus, A320, Fenix, ToLiss, GlassOut, BeyondATC, Microsoft Flight Simulator und X-Plane sind
Marken ihrer Inhaber. Privates, nicht-kommerzielles Hobbyprojekt, ohne Verbindung zu oder
Unterstützung durch diese Firmen. Nur für die Flugsimulation, nicht für die echte Luftfahrt.
Datenschutz: [PRIVACY](PRIVACY). Keine Gewährleistung (siehe Lizenz).
