#pragma once
#include <Arduino.h>

/** Verbindet mit dem in config.h hinterlegten WLAN. false = Timeout. */
bool wifi_connect(void);

/** Funk abschalten — spart Strom und gibt vor dem Rendern RAM frei. */
void wifi_shutdown(void);
