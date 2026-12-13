# Touch-Erweiterung (modifizierte Fassung)

Basis: https://github.com/rodavrow/plugin-xte-dcdu (GPL-3.0-or-later). Diese Fassung
bleibt unter derselben Lizenz.

## Änderungen

- `firmware/src/main.cpp`
  - Touch-Controller des AXS15231B (I2C 0x3B, SDA=GPIO4, SCL=GPIO8) wird alle 15 ms abgefragt.
  - Links und rechts je eine Touch-Spalte mit 4 Zeilen; sie senden dieselben Tasten-IDs
    wie die Hardwaretasten an P2. Die Bridge (msfs-dcdu.exe) bleibt unverändert.
  - Beim Drücken wird die Zone cyan umrandet, beim Loslassen wird das DCDU-Bild neu gezeichnet.
  - Finger beim Einschalten 3 s auf dem Display halten = WLAN-Einrichtung erneut starten.
  - Mutex für das Display, weil jetzt zwei Tasks zeichnen.
  - Drehung des Displays über `DISPLAY_ROTATION` einstellbar.
- `firmware/include/config.h`: neue Einstellungen `TOUCH_*` und `DISPLAY_ROTATION`.

## Belegung der Touch-Zonen (Display quer)

| Zeile | linke Spalte       | rechte Spalte      |
|-------|--------------------|--------------------|
| 1     | MSG−  (Taste 7)    | PGE−  (Taste 0)    |
| 2     | MSG+  (Taste 6)    | PGE+  (Taste 1)    |
| 3     | LSK1  (Taste 5)    | RSK1  (Taste 2)    |
| 4     | LSK2  (Taste 4)    | RSK2  (Taste 3)    |

## Einstellungen (in `platformio.ini` unter `build_flags` als `-D...=` setzbar)

| Name                   | Standard | Bedeutung                                       |
|------------------------|----------|-------------------------------------------------|
| `DISPLAY_ROTATION`     | 3        | 3 = USB-C rechts, 1 = USB-C links               |
| `TOUCH_ZONE_W`         | 150      | Breite der linken/rechten Touch-Spalte in Pixel |
| `TOUCH_INVERT_X/Y`     | 0        | Achse spiegeln, falls Touch seitenverkehrt ist  |
| `TOUCH_FEEDBACK`       | 1        | Rahmen um gedrückte Zone                        |
| `TOUCH_DEBUG`          | 0        | Koordinaten im seriellen Monitor ausgeben       |
| `TOUCH_ENABLED`        | 1        | Touch komplett aus-/einschalten                 |

## BRT / DIM (Helligkeit)

- Taster an P3: BRT = IO18, DIM = IO17, jeweils gegen GND.
- 10 Helligkeitsstufen per PWM auf der Hintergrundbeleuchtung (GPIO1).
- Gedrückt halten = Auto-Repeat. Die Stufe wird 2 s nach der letzten Änderung gespeichert
  und nach dem Einschalten wiederhergestellt.
- Rein lokal im Display, es wird nichts an den PC gesendet.

## Release-Fassung (Browser-Flasher, Bridge-GUI)

- `firmware/src/improv_serial.*`: WLAN-Einrichtung direkt auf der Flash-Webseite (Improv Serial).
  Das Captive Portal bleibt als zweiter Weg.
- `firmware/src/discovery.*`: Das Display antwortet auf UDP-Broadcast (Port 4712) und meldet sich
  per mDNS (`xte-dcdu.local`, `_xte-dcdu._tcp`). Niemand muss eine IP eintippen.
- `firmware/scripts/merge_bin.py`: Jeder Build erzeugt `xte-dcdu-full.bin` (Offset 0x0, inkl. boot_app0).
- `bridge/`: SimConnect.dll wird zur Laufzeit geladen (kein SDK zum Bauen, DLL wird nicht
  mitgeliefert), Display-Suche, neue GUI `DCDU-Bridge.exe` (Status-Lämpchen, Fragment-Auswahl,
  Autostart).
- `docs/`: Flash-Webseite für GitHub Pages; `.github/workflows/build.yml` baut alles und
  veröffentlicht bei einem Tag `v*` Release und Webseite.
