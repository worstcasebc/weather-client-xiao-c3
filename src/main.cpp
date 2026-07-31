/*
 * Wetteranzeige, komplett auf dem XIAO ESP32C3.
 *
 * Ablauf je Aufwachen: WLAN -> Open-Meteo -> WLAN aus -> Bild bandweise
 * rendern und ins Panel schieben -> Tiefschlaf. Es gibt keinen Server mehr.
 */
#include <Arduino.h>
#include <WiFi.h>
#include <esp_sleep.h>

#include "EPD_7in3e.h"
#include "battery.h"
#include "config.h"
#include "render.h"
#include "weather.h"
#include "wifi_connect.h"

static void deep_sleep(uint64_t seconds, const char* reason) {
    Serial.printf("[main] schlafe %llu s (%s)\n", (unsigned long long)seconds, reason);
    Serial.flush();
#if DEBUG_STAY_AWAKE
    // Kein Tiefschlaf: der USB-CDC-Port bliebe sonst nicht lange genug
    // bestehen, um das Log oben zu lesen.
    Serial.println("[main] DEBUG_STAY_AWAKE - bleibe wach, Reset zum Neustart");
    Serial.flush();
    while (true) { delay(1000); }
#else
    esp_sleep_enable_timer_wakeup(seconds * 1000000ULL);
    esp_deep_sleep_start();
#endif
}

void setup() {
    Serial.begin(115200);
    // Warten, bis der Host den CDC-Port geoeffnet hat — sonst gehen die ersten
    // Zeilen verloren. Ohne Monitor laeuft es nach dem Timeout normal weiter.
    const uint32_t serial_start = millis();
    while (!Serial && millis() - serial_start < SERIAL_READY_TIMEOUT_MS) {
        delay(10);
    }
    delay(200);
    Serial.println("\n[main] Aufwachen");

    // Zuerst messen: sobald der Sender laeuft oder das Panel refresht, bricht
    // die Zellspannung ein und der Ladestand saehe schlechter aus als er ist.
    BatteryState batt;
    batt.valid = false;
#if SHOW_BATTERY
    battery_read(batt);
#endif

    if (!wifi_connect()) {
        wifi_shutdown();
        deep_sleep(ERROR_SLEEP_SECONDS, "WLAN fehlgeschlagen");
    }

    wifi_sync_time();                // best effort, siehe unten

    WeatherData wx;
    const bool ok = weather_fetch(wx);
    wifi_shutdown();                 // Funk aus, bevor gerendert wird
    if (!ok) {
        deep_sleep(ERROR_SLEEP_SECONDS, "Abruf fehlgeschlagen");
    }

    // Zeitpunkt der Aktualisierung fuer die Kopfzeile. Ohne gestellte Uhr
    // bleibt der Zeitstempel der Wetterdaten — der liegt auf dem 15-Minuten-
    // Raster von Open-Meteo und ist damit bis zu eine Viertelstunde alt.
    const time_t now = time(nullptr);
    wx.updated_at = (now >= TIME_PLAUSIBLE_FROM) ? now : wx.current_dt;

    wx.battery_pct   = batt.percent;
    wx.battery_valid = batt.valid;

    EPD_7IN3E_InitPins(PIN_EPD_CS, PIN_EPD_DC, PIN_EPD_RST, PIN_EPD_BUSY,
                       PIN_EPD_SCK, PIN_EPD_MOSI, EPD_SPI_HZ);
    if (!EPD_7IN3E_Init()) {
        deep_sleep(ERROR_SLEEP_SECONDS, "Display antwortet nicht");
    }

    const bool shown = render_and_display(wx, LOCATION_NAME);
    EPD_7IN3E_Sleep();

    Serial.printf("[main] freier Heap: %u Bytes\n", (unsigned)ESP.getFreeHeap());
    deep_sleep(shown ? SLEEP_SECONDS : ERROR_SLEEP_SECONDS,
               shown ? "fertig" : "Refresh-Timeout");
}

void loop() { /* nicht erreicht — setup() endet im Tiefschlaf */ }
