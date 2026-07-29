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

void wifi_shutdown(void) {
    WiFi.disconnect(true, true);
    WiFi.mode(WIFI_OFF);
}
