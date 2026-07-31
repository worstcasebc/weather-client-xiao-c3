#pragma once
#include <Arduino.h>
#include <time.h>
#include "config.h"

struct HourPoint {
    time_t dt;
    float  temp;
};

struct DayPoint {
    time_t dt;          // lokale Mitternacht als Unix-Zeit
    float  tmin, tmax;
    char   icon[4];     // "01d"
};

static_assert(FORECAST_DAYS >= 1 && FORECAST_DAYS <= 7,
              "FORECAST_DAYS muss zwischen 1 und 7 liegen");

/**
 * Alles, was das Layout braucht — bewusst dieselben Felder wie der
 * WeatherSnapshot der Python-Version, damit der Renderer eins zu eins passt.
 */
struct WeatherData {
    time_t current_dt;      // Zeitstempel der Messwerte (Open-Meteo, 15-min-Raster)
    time_t updated_at;      // echte Uhrzeit des Bildaufbaus, siehe main.cpp
    float  temp;
    float  feels_like;
    int    humidity;        // %
    float  wind;            // m/s
    float  uvi;
    int    pressure;        // hPa
    int    visibility_m;
    char   icon[4];
    time_t sunrise, sunset;
    int    aqi;             // 1 = sehr gut .. 5 = sehr schlecht, 0 = unbekannt
    long   tz_offset_s;

    // Ladestand, in main.cpp vor dem WLAN gemessen (siehe battery.h)
    uint8_t battery_pct;
    bool    battery_valid;

    HourPoint hourly[CHART_POINTS];
    uint8_t   hourly_n;
    DayPoint  daily[FORECAST_DAYS];
    uint8_t   daily_n;
};

/** Holt Vorhersage und Luftqualitaet von Open-Meteo. Braucht ein aktives WLAN. */
bool weather_fetch(WeatherData& out);
