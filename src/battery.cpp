/*
 * Batteriespannung ueber einen externen Spannungsteiler an PIN_BATTERY.
 *
 * Der XIAO ESP32C3 hat keinen eingebauten Teiler; der Weg ueber A0 (D0/GPIO2)
 * mit zweimal 200 kOhm ist der, den Seeed selbst dokumentiert. Es ist auch der
 * einzig moegliche: ADC1 des C3 liegt auf GPIO0..GPIO4, und von denen bricht
 * das XIAO-Board nur GPIO2 (D0), GPIO3 (D1) und GPIO4 (D2) heraus — D1 und D2
 * haengen am Display. ADC2 (GPIO5) faellt aus, weil er mit aktivem WLAN nicht
 * nutzbar ist.
 *
 * analogReadMilliVolts() zieht die eFuse-Kalibrierung des Chips heran und
 * liefert damit deutlich bessere Werte als eine Rechnung ueber rohe Zaehlwerte.
 */
#include "battery.h"

#include <math.h>

#include "config.h"

// Entladekurve einer LiPo-Zelle, praktisch lastfrei. Zwischen den Stuetzstellen
// wird linear interpoliert. Eine gerade Linie von 4,2 auf 3,3 V waere grob
// falsch: die Zelle haengt den groessten Teil ihrer Kapazitaet um 3,8 V herum,
// eine lineare Abbildung wuerde dort viel zu schnell fallen.
struct CurvePoint { uint16_t mv; uint8_t pct; };

static const CurvePoint CURVE[] = {
    {4200, 100}, {4150, 95}, {4110, 90}, {4020, 80}, {3950, 70},
    {3870,  60}, {3840, 50}, {3800, 40}, {3770, 30}, {3730, 20},
    {3690,  10}, {3610,  5}, {3270,  0},
};
static const size_t CURVE_N = sizeof(CURVE) / sizeof(CURVE[0]);

static uint8_t percent_from_mv(uint16_t mv) {
    if (mv >= CURVE[0].mv)           return 100;
    if (mv <= CURVE[CURVE_N - 1].mv) return 0;

    for (size_t i = 1; i < CURVE_N; i++) {
        if (mv >= CURVE[i].mv) {
            const CurvePoint& hi = CURVE[i - 1];
            const CurvePoint& lo = CURVE[i];
            const int span = (int)hi.mv - (int)lo.mv;
            return (uint8_t)(lo.pct + ((int)hi.pct - (int)lo.pct) *
                                          ((int)mv - (int)lo.mv) / span);
        }
    }
    return 0;
}

void battery_read(BatteryState& out) {
    out.millivolts = 0;
    out.percent    = 0;
    out.valid      = false;

    // 12 dB Daempfung: bis rund 2,5 V bleibt die Kennlinie brauchbar linear.
    // Ein 1:2-Teiler liefert bei 4,2 V genau 2,1 V, das passt.
    analogSetPinAttenuation(PIN_BATTERY, ADC_11db);

    uint32_t sum = 0;
    for (int i = 0; i < BATT_SAMPLES; i++) {
        sum += analogReadMilliVolts(PIN_BATTERY);
    }
    const uint32_t at_pin = sum / BATT_SAMPLES;
    const uint32_t cell   = (uint32_t)lroundf((float)at_pin * BATT_DIVIDER);

    Serial.printf("[batt] %lu mV am Pin, Zelle %lu mV\n",
                  (unsigned long)at_pin, (unsigned long)cell);

    // Ohne angeloeteten Teiler haengt der Pin in der Luft und liefert Unsinn.
    // Lieber gar nichts anzeigen als einen erfundenen Ladestand.
    if (cell < BATT_PLAUSIBLE_MIN_MV || cell > BATT_PLAUSIBLE_MAX_MV) {
        Serial.println("[batt] unplausibel, Anzeige bleibt leer");
        return;
    }

    out.millivolts = (uint16_t)cell;
    out.percent    = percent_from_mv(out.millivolts);
    out.valid      = true;
    Serial.printf("[batt] %u %%\n", (unsigned)out.percent);
}
