# Wetteranzeige — Seeed XIAO ESP32C3 + Waveshare 7.3" e‑Paper HAT (E)

Der XIAO ESP32C3 holt die Daten selbst von
Open-Meteo, baut das Bild an Bord auf und schiebt es ins Panel.

Ausschließlich die sechs echten Panelfarben (Weiß, Schwarz, Rot, Gelb, Grün, Blau) 
werden verwendet, es wird nirgends gedithert.

> **Alles Einstellbare steht in [`src/config.h`](src/config.h)** — WLAN,
> Standort, Pinbelegung, Schlafzeit. Die Datei ist nicht im Repo und muss
> einmalig aus `src/config.example.h` kopiert werden. Details in
> [Abschnitt 2](#2-konfiguration--srcconfigh).

---

## 0. Screen

![Screenshot](/documentation/preview.png)

---

## 1. Verdrahtung

Der XIAO steckt in einem [Seeed XIAO ePaper Driver Board](https://wiki.seeedstudio.com/xiao_eink_expansion_board_v2/), das aber nur Akku, Ladeschaltung und Schalter beisteuert — **der FPC-Stecker des Boards bleibt leer**. Das Panel hängt mit den acht Leitungen des mitgelieferten Waveshare-Kabels direkt an den XIAO-Pins.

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
| —       | —          | **D0** / A0       | GPIO2  | Batterieteiler, [Abschnitt 7](#7-batterie) |

```
                    XIAO ESP32C3                  7.3" e-Paper HAT (E)
                 ┌──────────────────┐
                 │ 5V           GND ├──── braun ───── GND
                 │ GND          3V3 ├──── grau ────── VCC
                 │ 3V3          D10 ├──── blau ────── DIN
  Teiler ────────┤ D0            D9 │                     D8 und D9
  (Abschnitt 7)  │ D1            D8 │                     bleiben frei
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

* **Die Belegung des Driver Boards gilt hier nicht.** Über seinen FPC-Stecker
  würde das Board RST=D0, CS=D1, BUSY=D2, DC=D3, SCK=D8 und MOSI=D10
  erzwingen — und damit alle drei ADC-fähigen Pins des C3 belegen. Weil der
  Stecker leer bleibt, ist D0 frei und kann die Batteriespannung messen.
* **D8 (GPIO8) und D9 (GPIO9) bleiben frei, D0 (GPIO2) trägt den
  Batterieteiler.** Alle drei sind Strapping-Pins des ESP32‑C3. CLK lag
  ursprünglich auf D8, und der Chip blieb mit `boot:0x0` im USB-Download-Modus
  stehen, statt die App zu starten: Display leer, COM-Port verschwunden. Die
  naheliegende Erklärung — das Panel zieht CLK im Ruhezustand nach Masse, und
  GPIO8 = 0 zusammen mit GPIO9 = 0 ist laut Datenblatt ungültig — trägt
  allerdings nicht allein: GPIO9 hat einen internen Pull-up und ist
  unbeschaltet, liegt beim Reset also auf 1, und dann bootet der C3 unabhängig
  von GPIO8 aus dem Flash. Was damals wirklich passiert ist, ist nicht
  abschließend geklärt; ein Verdacht und der Test dazu stehen in Abschnitt 7.
  CLK liegt seitdem auf D5 (GPIO7) und läuft dort stabil.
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
bewusst **nicht** im Repo, aufgrund des WLAN-Passworts, und wird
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
| Sprache | `UI_LANG` | `LANG_DE`, `LANG_EN` oder `LANG_FR`. Siehe unten. |
| Uhrzeit | `SHOW_UPDATED`, `NTP_SERVER`, `NTP_TIMEOUT_MS` | Uhrzeit der Aktualisierung links oben. Siehe unten. |
| Batterie | `SHOW_BATTERY`, `PIN_BATTERY`, `BATT_DIVIDER`, `BATT_SAMPLES`, `BATT_PLAUSIBLE_*` | Ladestand rechts oben. Verdrahtung und Kalibrierung in [Abschnitt 7](#7-batterie). |
| Verdrahtung | `PIN_EPD_*`, `EPD_SPI_HZ` | GPIO-Nummern aus Abschnitt 1, SPI-Takt. |
| Display | `EPD_WIDTH`, `EPD_HEIGHT`, `EPD_BAND_H` | Panelgröße und Bandhöhe des Renderers. |
| Stundenchart | `CHART_POINTS`, `CHART_STEP_H` | 8 × 1 h, alternativ 8 × 3 h für 24 Stunden. |
| Unterste Zeile | `FORECAST_DAYS`, `SHOW_MOON` | Wie viele Tage, und ob rechts der Mond steht. Siehe unten. |
| Schlafzeiten | `SLEEP_SECONDS`, `ERROR_SLEEP_SECONDS` | Standard eine Stunde, bei Fehlern fünf Minuten. |
| Debug | `DEBUG_STAY_AWAKE`, `SERIAL_READY_TIMEOUT_MS` | Siehe unten. |

Anpassen musst du mindestens `WIFI_SSID`, `WIFI_PASSWORD`, `WX_LAT`, `WX_LON`
und `LOCATION_NAME`. Alles andere hat brauchbare Vorgaben.

**`UI_LANG`** wählt die Oberflächensprache. Die Texte stehen in
[`src/lang.h`](src/lang.h), die Auswahl passiert beim Übersetzen — nicht
gewählte Sprachen landen gar nicht erst im Flash. Russisch fehlt bewusst: die
`helv*`-Schriften von u8g2 gibt es nur als `_te` (Latin Extended). Kyrillisch
gäbe es nur mit einem anderen Schriftschnitt (`unifont`, `10x20`, `inr*`) oder
mit selbst erzeugten BDF-Fonts über `bdfconv`.

**`SHOW_UPDATED`** blendet links oben die Uhrzeit des Bildaufbaus ein, auf der
Grundlinie des Ortsnamens und bündig mit dem linken Rand der übrigen Elemente.
Die Zeit kommt aus der per NTP gestellten RTC. Die läuft im Tiefschlaf weiter,
NTP wird also nur beim Kaltstart wirklich gebraucht; danach kehrt der Abgleich
sofort zurück und SNTP zieht im Hintergrund nach. Ohne gestellte Uhr steht dort
der Zeitstempel der Wetterdaten — der liegt auf Open-Meteos 15-Minuten-Raster
und ist damit bis zu eine Viertelstunde alt. Ist `LOCATION_NAME` so lang, dass
der zentrierte Ortsname in die Ecke läuft, meldet das der serielle Monitor.

**`SHOW_MOON`** reserviert rechts in der untersten Zeile 208 px für die
Mondphase; die Tagesboxen teilen sich den Rest und rücken entsprechend
zusammen. `FORECAST_DAYS` (1…7) legt deren Anzahl fest. 5 Tage plus Mond füllt
die Breite sauber, 7 Tage passen nur mit `SHOW_MOON 0` — dann ist das Layout
wieder wie zuvor. Rechts neben der Scheibe stehen drei rechtsbündige Zeilen:
zu- oder abnehmend mit dem beleuchteten Anteil, darunter der **nähere** der
beiden Termine — bei zunehmendem Mond ist das immer der Vollmond, bei
abnehmendem der Neumond.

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

Den Ladestand kennt der PC natürlich nicht; `--battery 8` setzt ihn für die
Layoutprüfung, `--battery -1` blendet ihn aus. Vorgabe sind 76 %, mit `--demo`
volle 100 % — das ist der breiteste Text.

`UI_LANG`, `FORECAST_DAYS`, `SHOW_MOON`, `SHOW_UPDATED` und `SHOW_BATTERY`
liest das Werkzeug aus `src/config.h` mit. Die Sprachtabellen und die Mondrechnung liegen darin
allerdings ein zweites Mal (`LANGS`, `moon_phase`) — wer `src/lang.h` oder
`src/moon.cpp` ändert, muss das dort nachziehen, sonst zeigt die Vorschau etwas
anderes als das Panel.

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
Aufwachen → Akku messen → WLAN → NTP → Open-Meteo (Vorhersage + Luftqualität)
          → WLAN aus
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
| `wifi_connect.cpp` | WLAN an/aus, Uhr per SNTP stellen |
| `weather.cpp` | Open-Meteo abrufen, WMO-Codes auf Icons abbilden |
| `battery.cpp` | Zellspannung messen, Ladestand schätzen |
| `moon.cpp` | Mondphase, rein gerechnet |
| `canvas.cpp` | Bandweise Zeichenfläche, 4 bpp |
| `render.cpp` | Das Layout |
| `lang.h` | Oberflächentexte je Sprache |
| `EPD_7in3e.cpp` | Panel-Treiber (Waveshare-Sequenz, C3-SPI) |
| `icons_data.cpp` | generiert, nicht von Hand ändern |

Die Mondphase kostet keinen zweiten API-Aufruf — Open-Meteo liefert sie
ohnehin nicht. `moon.cpp` rechnet die Elongation, also den Abstand der
ekliptikalen Längen von Mond und Sonne: 0° ist Neumond, 180° Vollmond. Die
reine Mittelwertrechnung über den synodischen Monat läge bis zu 0,6 Tage
daneben, was bei „Vollmond in 6 Tagen" auffällt; deshalb stecken die größten
Störungsglieder aus Meeus (Kapitel 25 und 47) mit drin. Das reicht für rund
0,2° Genauigkeit, also etwa 20 Minuten im Termin. Gezeichnet wird die Scheibe
statt als Icon: der Terminator ist auf jeder Bildzeile eine um den Kosinus der
Elongation gestauchte Halbsehne, pro Zeile genügen also zwei waagerechte
Striche. Das spart Flash und die Sichel stimmt auf den Tag.

---

## 7. Batterie

Akku, Ladeschaltung und Schalter kommen vom Driver Board, der Messpfad ist
selbst zu löten. Warum der FPC-Stecker dabei leer bleiben muss, steht in
Abschnitt 1.

**Die Pinwahl ist nicht frei.** ADC1 des ESP32-C3 liegt auf GPIO0…GPIO4, ADC2
auf GPIO5. Von diesen bricht der XIAO nur GPIO2 (D0/A0), GPIO3 (D1/A1) und
GPIO4 (D2/A2) heraus; GPIO5 (D3) hängt an ADC2 und ist mit aktivem WLAN nicht
nutzbar. D1 und D2 gehen ans Display. Übrig bleibt **D0**, und das ist auch der
Pin, den [Seeeds eigene
Anleitung](https://wiki.seeedstudio.com/check_battery_voltage/) für den
ESP32C3 nennt. D6 und D7 helfen nicht: GPIO21 und GPIO20 haben keinen ADC.

Extern nötig sind zwei Widerstände:

```
   BAT+ ──[ 200k ]──┬──[ 200k ]── GND
                    │
                    ├──|100n|──── GND      (optional, aber empfohlen)
                    │
                    └──────────── D0 / A0

   4,2 V Zelle → 2,10 V am Pin
   3,0 V Zelle → 1,50 V am Pin
   Ruhestrom   → 10,5 µA
```

Der 100-nF-Kondensator ist nicht zwingend, senkt aber die Quellimpedanz
während der Abtastung und beruhigt die Messung spürbar. Wer den Ruhestrom
drücken will, nimmt 1 MΩ statt 200 kΩ (2,1 µA) — dann ist der Kondensator
Pflicht.

Gemessen wird in `battery.cpp` mit `analogReadMilliVolts()`, das die
eFuse-Kalibrierung des Chips heranzieht, gemittelt über `BATT_SAMPLES` Werte.
Die Messung passiert in `main.cpp` **vor** dem WLAN und vor dem Refresh: unter
Last bricht die Zellspannung ein und der Ladestand sähe schlechter aus als er
ist. Aus der Spannung wird der Ladestand über eine Stützstellenkurve
interpoliert, nicht linear — eine Gerade von 4,2 auf 3,3 V wäre grob falsch,
weil die Zelle den größten Teil ihrer Kapazität um 3,8 V herum verbringt.

Liegt der Messwert außerhalb von `BATT_PLAUSIBLE_MIN_MV`…`_MAX_MV`, bleibt die
Anzeige leer statt einen erfundenen Wert zu zeigen — so sieht man sofort, wenn
der Teiler fehlt oder ein Kontakt schlecht ist.

**Zum Kalibrieren** die Zellspannung am Multimeter messen und mit der Zeile
`[batt] ... mV am Pin, Zelle ... mV` im Log vergleichen. Weicht sie ab, ist
`BATT_DIVIDER` nachzuziehen; die Toleranz zweier 200-kΩ-Widerstände schlägt
voll auf das Verhältnis durch.

### Der Haken an D0

D0 ist **Strapping-Pin**. Der Teiler zieht ihn im Ruhezustand auf 1,5…2,1 V,
während die Schaltschwelle bei rund 2,48 V liegt — der ROM-Bootloader liest
dort also eine 0. Seeed dokumentiert diese Beschaltung ohne jede
Zusatzmaßnahme, in der Praxis läuft sie offenbar. Sollte der C3 nach dem Löten
trotzdem mit `boot:0x0` im Download-Modus hängen bleiben, gibt es zwei Wege:

1. Den Teiler über einen MOSFET abtrennen und D0 mit einem Pull-up nach 3V3
   beim Reset sicher auf High halten. Der Messpfad wird erst kurz vor der
   Messung eingeschaltet.
2. `SHOW_BATTERY 0` setzen und auf einen I²C-Fuel-Gauge (MAX17048 o. ä.) auf
   D6/D7 ausweichen. Der liefert Prozent statt einer geschätzten Kurve und hat
   keinen Ruhestrom durch den Teiler, kostet aber ein Modul und beide freien
   Digitalpins.

Zur Vorgeschichte: das `boot:0x0` aus Abschnitt 1 ging auf SCK an D8. Die
Begründung dort — GPIO8 = 0 zusammen mit GPIO9 = 0 — trägt allerdings nicht
allein, denn GPIO9 hat einen internen Pull-up und ist unbeschaltet, liegt beim
Reset also auf 1; dann bootet der C3 unabhängig von GPIO8 aus dem Flash.
Auffällig ist, dass D8 und D0 genau die Pins sind, die das Driver Board über
den FPC-Stecker für SCK und RST benutzt. Ob die Ursache eine verrutschte
Steckverbindung war, ließe sich mit einem Versuch klären: nur CLK von D5 auf D8
umstecken, sonst nichts ändern, Reset, Bootlog lesen.

---

## 8. Feature-Backlog

Erledigt: **I18n** (Deutsch, Englisch, Französisch — Russisch zurückgestellt,
Begründung in Abschnitt 2), **Moon**, **Update-Zeit** und **Battery-Level**
(Abschnitt 7).

Offen:

- **OTA**: Over-the-Air-Update, Upload mit PlatformIO-Mitteln aus VSCode,
  Aktualisierung zur vollen Stunde, danach zwei Minuten Wartezeit auf ein
  Update vor dem Tiefschlaf.
  - Die Partitionstabelle steht auf `huge_app.csv` und hat **genau eine
    App-Partition** — ohne `app1` schlägt `Update.begin()` fehl. Nötig wäre
    `min_spiffs.csv` (2 × 1,9 MB); die Firmware liegt bei ~1,4 MB, das passt
    mit Luft. Der Wechsel ändert das Flash-Layout, das nächste Flashen muss
    also einmalig über USB laufen.
  - Die volle Stunde ist einfach: die Uhr steht bereits (siehe
    `SHOW_UPDATED`), `SLEEP_SECONDS` wäre durch `3600 − (now % 3600)` zu
    ersetzen.
  - Das Zeitfenster ist der teure Teil: ein kompletter Zyklus kostet rund
    0,7 mAh, zwei Minuten WLAN-Leerlauf etwa 2,7 mAh — am Akku wäre das
    Warten auf ein Update, das fast nie kommt, der größte Verbraucher.
    Sinnvoller als „immer" wäre ein bedingtes Fenster: nur nach einem harten
    Reset, nur bei gesetztem Flag oder nur einmal täglich.
