#pragma once
#include "weather.h"

/**
 * Baut das 800x480-Bild bandweise auf und schiebt es ins Panel.
 * EPD_7IN3E_Init() muss vorher gelaufen sein.
 */
bool render_and_display(const WeatherData& wx, const char* location);
