# Wetteranzeige — Seeed XIAO ESP32C3 + Waveshare 7.3" e‑Paper HAT (E)

Standalone-Nachfolger des bisherigen Zweiteilers aus ESP‑WROOM‑32-Client und
Raspberry-Pi-Renderserver. Der XIAO ESP32C3 holt die Daten jetzt selbst von
Open-Meteo, baut das Bild an Bord auf und schiebt es ins Panel. Der Server
(`weather-server-rpi/`) wird nicht mehr gebraucht.

Layout, Icons und Datenpunkte sind unverändert. Neu ist, dass ausschließlich
die sechs echten Panelfarben (Weiß, Schwarz, Rot, Gelb, Grün, Blau) verwendet
werden — es wird nirgends gedithert.

> **Alles Einstellbare steht in [`src/config.h`](src/config.h)** — WLAN,
> Standort, Pinbelegung, Schlafzeit. Die Datei ist nicht im Repo und muss
> einmalig aus `src/config.example.h` kopiert werden. Details in
> [Abschnitt 2](#2-konfiguration--srcconfigh).

---

## 1. Verdrahtung

Es sind dieselben acht Leitungen wie bisher, nur an anderen GPIOs. Der
Farbcode ist der des mitgelieferten Waveshare-Kabels.

| HAT-Pin | Kabelfarbe | XIAO-Beschriftung | GPIO   | Funktion |
|---------|------------|-------------------|--------|----------|
| VCC     | grau       | **3V3**           | —      | 3,3 V Versorgung |
| GND     | braun      | **GND**           | —      | Masse |
| DIN     | blau       | **D10**           | GPIO10 | SPI MOSI |
| CLK     | gelb       | **D5**            | GPIO7  | SPI SCK |
| CS      | orange     | **D1**            | GPIO3  | Chip Select, low aktiv |
| DC      | grün       | **D2**            | GPIO4  | Data/Command |
| RST     | weiß       | **D3**            | GPIO5  | Reset, low aktiv |
| BUSY    | lila       | **D4**            | GPIO6  | Busy-Rückmeldung |

```
      XIAO ESP32C3                     7.3" e-Paper HAT (E)
   ┌──────────────────┐
   │ 5V           GND ├──── braun ───── GND
   │ GND          3V3 ├──── grau ────── VCC
   │ 3V3          D10 ├──── blau ────── DIN
   │ D0            D9 │                          D0, D8 und D9 bleiben frei
   │ D1            D8 │                          (Strapping / BOOT)
   │ D2            D7 │
   │ D3            D6 │
   │ D4            D5 ├──── gelb ────── CLK
   └──────────────────┘
        │  │  │  │
        │  │  │  └───────── lila ────── BUSY
        │  │  └──────────── weiß ────── RST
        │  └─────────────── grün ────── DC
        └────────────────── orange ──── CS
```

Zu beachten:

* **Nicht belegen: D0 (GPIO2), D8 (GPIO8) und D9 (GPIO9).** Das sind die
  Strapping-Pins des ESP32‑C3. CLK lag ursprünglich auf D8 — das Panel zieht
  die Leitung im Ruhezustand nach Masse, der ROM-Bootloader liest beim Reset
  GPIO8 = 0 zusammen mit GPIO9 = 0, und diese Kombination ist laut Datenblatt
  ungültig. Der Chip meldet dann `boot:0x0` und wartet im USB-Download-Modus,
  statt die App zu starten: Display bleibt leer, COM-Port verschwindet. CLK
  gehört deshalb auf D5 (GPIO7).
* **Versorgung nur aus 3V3, nicht aus 5V.** Das Panel und die Logik des HAT
  laufen mit 3,3 V. Der LDO des XIAO liefert bis ~700 mA, der Refresh zieht
  kurzzeitig deutlich weniger.
* Beim Refresh gibt es Stromspitzen. Wenn die Leitungen länger als ~20 cm
  sind, hilft ein Elko von 100 µF zwischen 3V3 und GND direkt am HAT.
* Sollte dein HAT einen neunten Pin **PWR** haben, gehört der an 3V3. Die
  Variante, die bisher am ESP‑WROOM‑32 lief, kommt mit den acht Leitungen aus.
* Die SPI-Taktrate steht in `src/config.h` auf 4 MHz. Mit kurzen Kabeln laufen
  auch 10 MHz.

Am Raspberry-Pi-40-poligen Stecker desselben HAT entsprechen die Signale
BCM 10 (DIN), BCM 11 (CLK), BCM 8 (CS), BCM 25 (DC), BCM 17 (RST) und
BCM 24 (BUSY) — falls du lieber dort abgreifst.

---

## 2. Konfiguration — `src/config.h`

Sämtliche Einstellungen des Projekts stecken in dieser einen Datei. Sie ist
bewusst **nicht** im Repo, weil dort dein WLAN-Passwort landet, und wird
einmalig aus der Vorlage erzeugt:

```bash
cp src/config.example.h src/config.h
```

Ohne diesen Schritt schlägt schon die Übersetzung fehl — `config.h` wird von
fast jeder Quelldatei eingebunden.

| Block | Konstanten | Wofür |
|-------|-----------|-------|
| WLAN | `WIFI_SSID`, `WIFI_PASSWORD`, `WIFI_TIMEOUT_MS` | Zugangsdaten. Nur 2,4 GHz — der C3 kann kein 5 GHz. |
| Standort | `WX_LAT`, `WX_LON`, `LOCATION_NAME` | Koordinaten für Open-Meteo und die Überschrift. Kein API-Key nötig. |
| Verdrahtung | `PIN_EPD_*`, `EPD_SPI_HZ` | GPIO-Nummern aus Abschnitt 1, SPI-Takt. |
| Display | `EPD_WIDTH`, `EPD_HEIGHT`, `EPD_BAND_H` | Panelgröße und Bandhöhe des Renderers. |
| Stundenchart | `CHART_POINTS`, `CHART_STEP_H` | 8 × 1 h, alternativ 8 × 3 h für 24 Stunden. |
| Schlafzeiten | `SLEEP_SECONDS`, `ERROR_SLEEP_SECONDS` | Standard eine Stunde, bei Fehlern fünf Minuten. |
| Debug | `DEBUG_STAY_AWAKE`, `SERIAL_READY_TIMEOUT_MS` | Siehe unten. |

Anpassen musst du mindestens `WIFI_SSID`, `WIFI_PASSWORD`, `WX_LAT`, `WX_LON`
und `LOCATION_NAME`. Alles andere hat brauchbare Vorgaben.

**`DEBUG_STAY_AWAKE`** ist die Stellschraube für die Fehlersuche. Im Tiefschlaf
schaltet der C3 sein USB-Peripheral ab, der COM-Port verschwindet und mit ihm
das Log — genau dann, wenn man es bräuchte. Auf `1` gesetzt bleibt der Chip
nach dem Durchlauf wach, der Monitor kann sich in Ruhe verbinden. Für den
Normalbetrieb wieder auf `0`.

> **Wenn du die Pinbelegung änderst, zieh es in `src/config.example.h` nach.**
> Die echte `config.h` ist ignoriert; ohne das Nachziehen geht eine
> Hardware-Korrektur beim nächsten Klonen verloren.

---

## 3. Einrichten und Flashen

```bash
cd weather-client-xiao-c3
cp src/config.example.h src/config.h     # siehe Abschnitt 2
pio run -t upload
pio device monitor
```

Der XIAO meldet sich über den nativen USB-Port; ein separater Serial-Adapter
ist nicht nötig. Falls der Upload nicht startet: BOOT gedrückt halten, kurz
RESET tippen, BOOT loslassen.

Der Upload läuft mit `--no-stub` (in `platformio.ini` gesetzt). Der
Stub-Flasher stürzt auf der USB-Serial/JTAG-Bridge des C3 reproduzierbar ab
(`Invalid head of packet`, `Guru Meditation Error`); ohne ihn ist der Upload
etwas langsamer, aber zuverlässig.

---

## 4. Vorschau am PC

Bevor du flashst, kannst du das fertige Bild als PNG erzeugen. Das Werkzeug
benutzt dieselben Koordinaten, dieselben u8g2-Schriften (echte Glyphen, kein
Ersatz-Font) und dieselbe Icon-Quantisierung wie die Firmware:

```bash
python tools/preview_layout.py                # Live-Daten, schreibt preview.png
python tools/preview_layout.py --demo         # ohne Netz, mit Extremwerten
python tools/preview_layout.py --scale 2 -o gross.png
```

Voraussetzung ist ein einmaliges `pio pkg install`, damit die u8g2-Fontdatei
lokal vorliegt. Benötigt Pillow.

---

## 5. Icons

Die Icons stammen unverändert aus `../weather-server-rpi/assets/icons` und
liegen als 4‑bpp-Bitmaps im Flash (≈145 KiB). Neu erzeugen:

```bash
python tools/convert_icons.py
python tools/convert_icons.py --preview icons.png    # Kontrollbild
```

Das schreibt `src/icons_data.cpp`. Die Farbreduktion ist farbtonerhaltend
statt „nächste Farbe": Die hellblauen Wolken der Iconserie würden sonst auf
Weiß kippen und auf weißem Grund verschwinden. Jede Farbgrenze bekommt
zusätzlich eine 1 px starke schwarze Kontur, damit sich überlappende Flächen
auch in der 40‑px-Variante noch trennen.

Eingebunden sind die zwölf Wettersymbole, die die WMO-Zuordnung überhaupt
erreichen kann (`01d/n`, `02d/n`, `03d`, `04d`, `09d`, `10d/n`, `11d`, `13d`,
`50d`) in 150 px und 40 px sowie die acht Datenpunkt-Symbole in 32 px.

---

## 6. Wie es intern läuft

```
Aufwachen → WLAN → Open-Meteo (Vorhersage + Luftqualität) → WLAN aus
          → Panel initialisieren → Bild bandweise rendern und senden
          → Panel schlafen → Deep Sleep
```

Der ESP32‑C3 hat 400 KB SRAM und kein PSRAM, ein vollständiger Framebuffer
bräuchte allein 192 KB. Deshalb hält `BandCanvas` (siehe `src/canvas.h`) immer
nur einen 48 Zeilen hohen Streifen im RAM — 19,2 KB — und rendert das Layout
zehnmal, jeweils auf das aktuelle Band beschnitten. Nach außen verhält sich
die Klasse wie ein volles 800×480-Adafruit_GFX-Display, alle Zeichenbefehle
rechnen in absoluten Bildkoordinaten. Die Bänder gehen direkt nacheinander in
den laufenden 0x10-Datenstrom des Panels.

| Datei | Aufgabe |
|-------|---------|
| `main.cpp` | Ablaufsteuerung und Deep Sleep |
| `wifi_connect.cpp` | WLAN an/aus |
| `weather.cpp` | Open-Meteo abrufen, WMO-Codes auf Icons abbilden |
| `canvas.cpp` | Bandweise Zeichenfläche, 4 bpp |
| `render.cpp` | Das Layout |
| `EPD_7in3e.cpp` | Panel-Treiber (Waveshare-Sequenz, C3-SPI) |
| `icons_data.cpp` | generiert, nicht von Hand ändern |

---

## 7. Unterschiede zur Server-Version

* Kein Dithering mehr. Grau gibt es auf dem Panel nicht, deshalb sind die
  Hilfslinien des Charts blau gepunktet statt hellgrau.
* Die Tageshöchst- und -tiefstwerte in der Wochenvorhersage stehen in Rot
  bzw. Blau. Wer es wie vorher einfarbig will, ersetzt in `render.cpp` am Ende
  von `draw_forecast()` `CL_RED` und `CL_BLUE` durch `CL_BLACK`.
* Die Schriften sind u8g2-Bitmapfonts statt Noto/Arial, ausgesucht nach
  Versalhöhe, damit die Textgrößen denen der Pillow-Version entsprechen.
* Das Stundenchart zeigt wie bisher acht aufeinanderfolgende Stunden. Über
  `CHART_STEP_H` in `config.h` lässt sich auf 3‑Stunden-Schritte (also 24 h)
  umstellen.
* Die Zeitzone kommt aus der API (`utc_offset_seconds`), es wird kein NTP und
  keine TZ-Datenbank gebraucht.
