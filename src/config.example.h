#pragma once

// ============================================================================
//  WLAN
// ============================================================================
#define WIFI_SSID       "MeinWLAN"
#define WIFI_PASSWORD   "geheim"
#define WIFI_TIMEOUT_MS 20000

// ============================================================================
//  Standort — Open-Meteo braucht keinen API-Key
// ============================================================================
#define WX_LAT          50.30
#define WX_LON          8.27
#define LOCATION_NAME   "Bad Camberg"

#define HTTP_TIMEOUT_MS 15000

// ============================================================================
//  Sprache der Oberflaeche
//  LANG_DE, LANG_EN oder LANG_FR. Die Texte stehen in src/lang.h, nicht
//  gewaehlte Sprachen kosten kein Flash. Russisch fehlt: die helv*-Fonts von
//  u8g2 bringen kein Kyrillisch mit.
// ============================================================================
#define UI_LANG  LANG_DE

// ============================================================================
//  Uhrzeit
//  Fuer "Stand HH:MM" in der Kopfzeile. Die Uhr laeuft im Tiefschlaf weiter,
//  NTP wird also nur beim ersten Start wirklich gebraucht. Schlaegt es fehl,
//  zeigt die Kopfzeile den Zeitstempel der Wetterdaten (auf 15 min gerundet).
//  Die Zeitzone kommt von Open-Meteo, hier laeuft alles in UTC.
// ============================================================================
#define SHOW_UPDATED     1
#define NTP_SERVER       "pool.ntp.org"
#define NTP_TIMEOUT_MS   5000

// ============================================================================
//  Batterie
//  Externer Spannungsteiler 200k/200k von BAT+ nach GND, Abgriff auf D0.
//  D0 (GPIO2) ist der einzige moegliche Pin: ADC1 des C3 liegt auf GPIO0..4,
//  das XIAO-Board bricht davon nur GPIO2/3/4 heraus, und GPIO3/GPIO4 haengen
//  am Display. ADC2 (GPIO5) ist mit aktivem WLAN nicht nutzbar.
//
//  ACHTUNG: D0 ist Strapping-Pin. Der Teiler zieht ihn im Ruhezustand auf
//  1,5..2,1 V, die Schaltschwelle liegt bei rund 2,48 V. Seeed dokumentiert
//  genau diese Beschaltung ohne Zusatzmassnahme; falls der C3 damit trotzdem
//  im Download-Modus haengen bleibt (boot:0x0), siehe README Abschnitt 7.
//
//  BATT_DIVIDER ist (R1+R2)/R2, bei zwei gleichen Widerstaenden also 2,0.
//  Zum Kalibrieren die Zellspannung am Multimeter messen und den Wert so
//  nachziehen, dass die Zeile "[batt] ... Zelle ... mV" im Log passt.
// ============================================================================
#define SHOW_BATTERY   1
#define PIN_BATTERY    2        // D0 / A0
#define BATT_DIVIDER   2.0f
#define BATT_SAMPLES   16

// Ausserhalb dieses Fensters gilt die Messung als "kein Teiler angeschlossen"
// und die Anzeige bleibt leer, statt einen erfundenen Wert zu zeigen.
#define BATT_PLAUSIBLE_MIN_MV  2500
#define BATT_PLAUSIBLE_MAX_MV  4600

// ============================================================================
//  Verdrahtung XIAO ESP32C3 <-> 7.3" e-Paper HAT (E)
//  Die Zahlen sind GPIO-Nummern, in Klammern die Beschriftung der XIAO-Platine.
//
//  GPIO2 (D0), GPIO8 (D8) und GPIO9 (D9) sind Strapping-Pins des ESP32-C3 und
//  bleiben alle drei frei. D8 war frueher SCK — das Panel zieht CLK im Ruhe-
//  zustand nach Masse, der ROM-Bootloader liest beim Reset GPIO8 = 0 und
//  GPIO9 = 0 und das ist laut Datenblatt eine ungueltige Kombination: der Chip
//  geht in den USB-Download-Modus ("boot:0x0") statt die App zu starten.
//  SCK liegt deshalb auf D5/GPIO7 — frei und kein Strapping-Pin. Der C3 hat
//  eine GPIO-Matrix, SPI funktioniert dort unveraendert.
// ============================================================================
#define PIN_EPD_CS     3   // D1  -> CS   (orange)
#define PIN_EPD_DC     4   // D2  -> DC   (gruen)
#define PIN_EPD_RST    5   // D3  -> RST  (weiss)
#define PIN_EPD_BUSY   6   // D4  -> BUSY (lila)
#define PIN_EPD_SCK    7   // D5  -> CLK  (gelb)
#define PIN_EPD_MOSI  10   // D10 -> DIN  (blau)

// 4 MHz sind mit Dupont-Kabeln zuverlaessig; bis 10 MHz funktioniert meist
// ebenfalls und verkuerzt die Uebertragung von ~0,4 s auf ~0,2 s.
#define EPD_SPI_HZ    4000000

// ============================================================================
//  Display
// ============================================================================
#define EPD_WIDTH   800
#define EPD_HEIGHT  480

// Das Bild wird bandweise gerendert, damit kein 192-KB-Framebuffer noetig ist.
// EPD_HEIGHT muss ohne Rest durch EPD_BAND_H teilbar sein.
#define EPD_BAND_H  48

// ============================================================================
//  Stundenchart
//  CHART_POINTS Messpunkte im Abstand CHART_STEP_H Stunden.
//  8 x 1 h = die naechsten 8 Stunden (wie in der Server-Version).
//  8 x 3 h wuerde 24 Stunden abdecken.
// ============================================================================
#define CHART_POINTS  8
#define CHART_STEP_H  1

// ============================================================================
//  Vorhersage und Mondphase
//  Beides teilt sich die unterste Zeile: SHOW_MOON reserviert rechts 208 px
//  fuer die Mondanzeige, die Tagesboxen ruecken entsprechend zusammen.
//  5 Tage + Mond fuellt die Breite sauber; 7 Tage passen nur ohne Mond.
//  FORECAST_DAYS darf 1..7 sein.
// ============================================================================
#define FORECAST_DAYS  5
#define SHOW_MOON      1

// ============================================================================
//  Schlafzeiten
// ============================================================================
#define SLEEP_SECONDS        3600ULL
#define ERROR_SLEEP_SECONDS   300ULL

// ============================================================================
//  Debug
//  Im Tiefschlaf schaltet der C3 sein USB-Peripheral ab, der COM-Port
//  verschwindet und mit ihm das Log. Auf 1 gesetzt bleibt der Chip stattdessen
//  wach, sodass sich der serielle Monitor in Ruhe verbinden kann.
//  Fuer den Normalbetrieb auf 0 lassen.
// ============================================================================
#define DEBUG_STAY_AWAKE  0

// Wartezeit, bis der USB-CDC-Port beim Host angemeldet ist. Ohne das gehen die
// ersten Zeilen verloren.
#define SERIAL_READY_TIMEOUT_MS  3000
