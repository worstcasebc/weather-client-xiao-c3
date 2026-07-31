#pragma once
#include <Arduino.h>
#include <time.h>

/**
 * Untergrenze fuer eine plausible Uhrzeit (2023-11). Nach einem Kaltstart
 * steht die RTC auf 1970, daran laesst sich eine ungestellte Uhr erkennen.
 */
static const time_t TIME_PLAUSIBLE_FROM = 1700000000;

/** Verbindet mit dem in config.h hinterlegten WLAN. false = Timeout. */
bool wifi_connect(void);

/**
 * Systemuhr per SNTP stellen (UTC). Braucht ein aktives WLAN. Die RTC laeuft
 * im Tiefschlaf weiter, ab dem zweiten Aufwachen ist die Zeit also schon
 * gesetzt und die Funktion kehrt sofort zurueck. false = keine gueltige Zeit.
 */
bool wifi_sync_time(void);

/** Funk abschalten — spart Strom und gibt vor dem Rendern RAM frei. */
void wifi_shutdown(void);
