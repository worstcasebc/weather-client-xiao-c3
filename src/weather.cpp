#include "weather.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

#include "config.h"

#define CHART_SPAN_H (CHART_POINTS * CHART_STEP_H)
static const int FORECAST_HOURS = (CHART_SPAN_H + 2 > 24) ? (CHART_SPAN_H + 2) : 24;

/* WMO-Wettercode -> Stamm des OWM-Iconnamens. Gleiche Tabelle wie in
   meteo_client.py, damit dieselben Icons wie bisher erscheinen. */
static const char* wmo_stem(int code) {
    switch (code) {
        case 0:  return "01";                            // Klar
        case 1:  return "02";                            // Ueberwiegend klar
        case 2:  return "03";                            // Teils bewoelkt
        case 3:  return "04";                            // Bedeckt
        case 45: case 48: return "50";                   // Nebel
        case 51: case 53: case 55: case 56: case 57:     // Niesel
        case 80: case 81: case 82: return "09";          // Schauer
        case 61: case 63: case 65: case 66: case 67: return "10";  // Regen
        case 71: case 73: case 75: case 77:
        case 85: case 86: return "13";                   // Schnee
        case 95: case 96: case 99: return "11";          // Gewitter
        default: return "01";
    }
}

static void icon_code(int wmo, int is_day, char out[4]) {
    const char* stem = wmo_stem(wmo);
    out[0] = stem[0];
    out[1] = stem[1];
    out[2] = is_day ? 'd' : 'n';
    out[3] = '\0';
}

/** European AQI (0..100+) auf die fuenf Stufen des Layouts abbilden. */
static int aqi_band(int value) {
    if (value < 0)  return 0;
    if (value < 20) return 1;
    if (value < 40) return 2;
    if (value < 60) return 3;
    if (value < 80) return 4;
    return 5;
}

static bool http_get_json(const char* url, JsonDocument& doc) {
    WiFiClientSecure client;
    client.setInsecure();               // Open-Meteo liefert nur Wetterdaten,
                                        // Zertifikatspinning waere hier Ballast
    HTTPClient http;
    http.setConnectTimeout(HTTP_TIMEOUT_MS);
    http.setTimeout(HTTP_TIMEOUT_MS);
    http.setReuse(false);
    // Open-Meteo antwortet per HTTP/1.1 mit "Transfer-Encoding: chunked".
    // getStream() liefert den rohen Socket, dekodiert die Chunks also nicht —
    // ArduinoJson bekaeme die Laengenpraefixe zu sehen und meldet InvalidInput.
    // HTTP/1.0 schaltet Chunking und Kompression ab, der Body kommt am Stueck.
    http.useHTTP10(true);

    if (!http.begin(client, url)) {
        Serial.println("[http] begin fehlgeschlagen");
        return false;
    }
    const int code = http.GET();
    if (code != HTTP_CODE_OK) {
        Serial.printf("[http] HTTP %d\n", code);
        http.end();
        return false;
    }

    const DeserializationError err = deserializeJson(doc, http.getStream());
    http.end();
    if (err) {
        Serial.printf("[json] %s\n", err.c_str());
        return false;
    }
    return true;
}

static int fetch_aqi(void) {
    char url[224];
    snprintf(url, sizeof(url),
             "https://air-quality-api.open-meteo.com/v1/air-quality"
             "?latitude=%.4f&longitude=%.4f&current=european_aqi"
             "&timezone=auto&timeformat=unixtime",
             (double)WX_LAT, (double)WX_LON);

    JsonDocument doc;
    if (!http_get_json(url, doc)) return 0;

    JsonVariant v = doc["current"]["european_aqi"];
    if (v.isNull()) return 0;
    return aqi_band(v.as<int>());
}

bool weather_fetch(WeatherData& out) {
    memset(&out, 0, sizeof(out));

    char url[640];
    snprintf(url, sizeof(url),
             "https://api.open-meteo.com/v1/forecast"
             "?latitude=%.4f&longitude=%.4f"
             "&timezone=auto&timeformat=unixtime&wind_speed_unit=ms"
             "&current=temperature_2m,apparent_temperature,relative_humidity_2m,"
             "weather_code,wind_speed_10m,surface_pressure,cloud_cover,is_day"
             "&hourly=temperature_2m,visibility,uv_index"
             "&daily=temperature_2m_max,temperature_2m_min,weather_code,sunrise,sunset"
             "&forecast_days=%d&forecast_hours=%d",
             (double)WX_LAT, (double)WX_LON, FORECAST_DAYS, FORECAST_HOURS);

    JsonDocument doc;
    if (!http_get_json(url, doc)) return false;

    out.tz_offset_s = doc["utc_offset_seconds"] | 0L;

    JsonObject cur = doc["current"];
    if (cur.isNull()) {
        Serial.println("[wx] Antwort ohne current-Block");
        return false;
    }
    out.current_dt   = (time_t)(cur["time"].as<uint32_t>());
    out.temp         = cur["temperature_2m"]      | 0.0f;
    out.feels_like   = cur["apparent_temperature"] | out.temp;
    out.humidity     = cur["relative_humidity_2m"] | 0;
    out.wind         = cur["wind_speed_10m"]       | 0.0f;
    out.pressure     = (int)lroundf(cur["surface_pressure"] | 0.0f);
    icon_code(cur["weather_code"] | 0, cur["is_day"] | 1, out.icon);

    // ---------------- stuendlich ----------------
    JsonArray h_time = doc["hourly"]["time"];
    JsonArray h_temp = doc["hourly"]["temperature_2m"];
    JsonArray h_vis  = doc["hourly"]["visibility"];
    JsonArray h_uv   = doc["hourly"]["uv_index"];

    // Erster Slot ab "jetzt" — wie in der Python-Version.
    size_t start = 0;
    for (size_t i = 0; i < h_time.size(); i++) {
        if ((time_t)(h_time[i].as<uint32_t>()) >= out.current_dt) { start = i; break; }
    }

    // UV und Sichtweite bietet Open-Meteo nicht im current-Block.
    out.uvi          = h_uv[start]  | 0.0f;
    out.visibility_m = (int)(h_vis[start] | 0.0f);

    for (uint8_t k = 0; k < CHART_POINTS; k++) {
        const size_t idx = start + (size_t)k * CHART_STEP_H;
        if (idx >= h_time.size()) break;
        out.hourly[out.hourly_n].dt   = (time_t)(h_time[idx].as<uint32_t>());
        out.hourly[out.hourly_n].temp = h_temp[idx] | 0.0f;
        out.hourly_n++;
    }

    // ---------------- taeglich ----------------
    JsonArray d_time = doc["daily"]["time"];
    JsonArray d_max  = doc["daily"]["temperature_2m_max"];
    JsonArray d_min  = doc["daily"]["temperature_2m_min"];
    JsonArray d_code = doc["daily"]["weather_code"];

    for (size_t i = 0; i < d_time.size() && out.daily_n < FORECAST_DAYS; i++) {
        DayPoint& d = out.daily[out.daily_n];
        d.dt   = (time_t)(d_time[i].as<uint32_t>());
        d.tmax = d_max[i] | 0.0f;
        d.tmin = d_min[i] | 0.0f;
        icon_code(d_code[i] | 0, 1, d.icon);   // Tagesuebersicht immer als Tag-Icon
        out.daily_n++;
    }

    out.sunrise = (time_t)(doc["daily"]["sunrise"][0].as<uint32_t>());
    out.sunset  = (time_t)(doc["daily"]["sunset"][0].as<uint32_t>());

    if (out.hourly_n == 0 || out.daily_n == 0) {
        Serial.println("[wx] unvollstaendige Antwort");
        return false;
    }

    Serial.printf("[wx] %.1f C, gefuehlt %.1f C, %d%%, %.1f m/s, %d hPa, %u h / %u d\n",
                  out.temp, out.feels_like, out.humidity, out.wind, out.pressure,
                  out.hourly_n, out.daily_n);

    // Luftqualitaet ist optional — ein Fehler darf das Bild nicht verhindern.
    out.aqi = fetch_aqi();
    return true;
}
