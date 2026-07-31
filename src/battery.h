#pragma once
#include <Arduino.h>

/** Ladestand der Zelle. valid = false, wenn nichts Plausibles am Pin haengt. */
struct BatteryState {
    uint16_t millivolts;   // an der Zelle, Teiler schon herausgerechnet
    uint8_t  percent;      // 0..100
    bool     valid;
};

/**
 * Einmal messen. Moeglichst frueh aufrufen — vor WLAN und vor dem Refresh,
 * denn unter Last bricht die Zellspannung ein und der Wert waere zu pessimistisch.
 */
void battery_read(BatteryState& out);
