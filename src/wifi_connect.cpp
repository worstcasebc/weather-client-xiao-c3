#include "wifi_connect.h"
#include <WiFi.h>
#include "config.h"

bool wifi_connect(void) {
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    const uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED) {
        if (millis() - start > WIFI_TIMEOUT_MS) {
            Serial.println("[wifi] Timeout");
            return false;
        }
        delay(100);
    }
    Serial.printf("[wifi] verbunden, IP %s, RSSI %d dBm\n",
                  WiFi.localIP().toString().c_str(), WiFi.RSSI());
    return true;
}

bool wifi_sync_time(void) {
    // UTC — die Zeitzone des Standorts liefert Open-Meteo im Wetterabruf mit,
    // der Renderer rechnet damit selbst um.
    configTime(0, 0, NTP_SERVER);

    const uint32_t start = millis();
    while (time(nullptr) < TIME_PLAUSIBLE_FROM) {
        if (millis() - start > NTP_TIMEOUT_MS) {
            Serial.println("[ntp] Timeout, Uhr bleibt ungestellt");
            return false;
        }
        delay(50);
    }

    // Beim zweiten und jedem weiteren Aufwachen laeuft die RTC schon richtig;
    // die Schleife oben bricht dann sofort ab, waehrend SNTP im Hintergrund
    // nachzieht. Der Versatz ueber eine Stunde Tiefschlaf liegt bei Sekunden.
    Serial.printf("[ntp] Uhr steht auf %lu\n", (unsigned long)time(nullptr));
    return true;
}

void wifi_shutdown(void) {
    WiFi.disconnect(true, true);
    WiFi.mode(WIFI_OFF);
}
