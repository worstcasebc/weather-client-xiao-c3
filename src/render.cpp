/*
 * Layout wie in render.py des Server-Projekts (800x480):
 *   Header    0..72    Ortsname (gross, zentriert) + Datum
 *   Today    72..255   links Icon + Temperatur | rechts 4x2-Datenraster
 *   Chart   255..370   Stundentemperatur als Linie
 *   Forecast 370..480  7 Tage in Boxen
 *
 * Unterschied zur Server-Version: statt Graustufen und Dithering nur die
 * sechs Panelfarben. Die grauen Hilfslinien des Charts sind deshalb blau
 * gepunktet, Tageshoechst- und -tiefstwert stehen in Rot bzw. Blau.
 */
#include "render.h"

#include <U8g2_for_Adafruit_GFX.h>
#include <math.h>
#include <time.h>

#include "EPD_7in3e.h"
#include "canvas.h"
#include "config.h"
#include "icons.h"

// ---------------------------------------------------------------- Schriften
// Ausgesucht nach Versalhoehe, damit die Textgroessen denen der Pillow-Version
// entsprechen (PIL-Groesse x 0,716 ~ Versalhoehe).
#define F_TITLE     u8g2_font_helvB24_te   // war PIL 40 bold
#define F_DATE      u8g2_font_helvR14_te   // war PIL 20
#define F_TEMP      u8g2_font_logisoso78_tn// war PIL 96 bold
#define F_TEMPUNIT  u8g2_font_helvB24_te   // war PIL 36 bold
#define F_FEELS     u8g2_font_helvR14_te   // war PIL 20
#define F_LABEL     u8g2_font_helvR08_te   // war PIL 13
#define F_VALUE     u8g2_font_helvB14_te   // war PIL 20 bold
#define F_UNIT      u8g2_font_helvR08_te   // war PIL 12
#define F_AXIS      u8g2_font_helvR08_te   // war PIL 11
#define F_WDAY      u8g2_font_helvB12_te   // war PIL 18 bold
#define F_MINMAX    u8g2_font_helvB10_te   // war PIL 16 bold

static uint8_t              s_band[EPD_WIDTH * EPD_BAND_H / 2];
static U8G2_FOR_ADAFRUIT_GFX u8g2;

static const char* DE_WEEKDAY[7] = {
    "Montag", "Dienstag", "Mittwoch", "Donnerstag", "Freitag", "Samstag", "Sonntag"};
static const char* DE_WEEKDAY_SHORT[7] = {"Mo", "Di", "Mi", "Do", "Fr", "Sa", "So"};
static const char* DE_MONTH[12] = {
    "Januar", "Februar", "März", "April", "Mai", "Juni",
    "Juli", "August", "September", "Oktober", "November", "Dezember"};

// ---------------------------------------------------------------- Helfer

enum Anchor { AL, AM, AR };   // linksbuendig, zentriert, rechtsbuendig

/**
 * Text setzen. capTop ist die Oberkante der Versalien — dieselbe Bezugslinie,
 * die Pillow mit anchor="...a" benutzt, damit die Y-Werte aus render.py
 * direkt uebernommen werden koennen.
 * Rueckgabe: rechte Kante des gesetzten Textes.
 */
static int16_t drawText(int16_t x, int16_t capTop, const char* s,
                        Anchor a, const uint8_t* font, uint16_t color) {
    u8g2.setFont(font);
    // u8g2_SetFont() setzt is_transparent bei jedem Fontwechsel auf 0 zurueck.
    // Ohne dieses Nachziehen fuellt der Decoder die Hintergrund-Runs mit
    // bg_color (Default 0 = CL_BLACK) und jede Glyphe wird ein schwarzer Kasten.
    u8g2.setFontMode(1);
    u8g2.setForegroundColor(color);
    const int16_t w  = u8g2.getUTF8Width(s);
    const int16_t x0 = (a == AL) ? x : (a == AM ? (int16_t)(x - w / 2) : (int16_t)(x - w));
    u8g2.drawUTF8(x0, (int16_t)(capTop + u8g2.getFontAscent()), s);
    return (int16_t)(x0 + w);
}

/** Unix-Zeit in der vom Snapshot vorgegebenen Zeitzone zerlegen. */
static void local_tm(time_t utc, long tz_offset_s, struct tm& out) {
    const time_t shifted = utc + (time_t)tz_offset_s;
    gmtime_r(&shifted, &out);
}

static uint8_t weekday_idx(const struct tm& t) {
    return (uint8_t)((t.tm_wday + 6) % 7);   // tm: 0 = Sonntag, wir: 0 = Montag
}

static void format_hhmm(time_t ts, long tz, char* buf, size_t n) {
    struct tm t;
    local_tm(ts, tz, t);
    snprintf(buf, n, "%02d:%02d", t.tm_hour, t.tm_min);
}

static void format_visibility(int meters, char* buf, size_t n) {
    if (meters <= 0) { snprintf(buf, n, "-"); return; }
    const float km = meters / 1000.0f;
    if (km >= 10.0f) snprintf(buf, n, ">10 km");
    else             snprintf(buf, n, "%.1f km", km);
}

static const char* aqi_label(int band) {
    switch (band) {
        case 1: return "Sehr gut";
        case 2: return "Gut";
        case 3: return "Mäßig";
        case 4: return "Schlecht";
        case 5: return "Sehr schlecht";
        default: return "-";
    }
}

// ---------------------------------------------------------------- Header

static void draw_header(BandCanvas& c, const WeatherData& wx, const char* location) {
    if (!c.touchesBand(0, 72)) return;

    drawText(400, 16, location, AM, F_TITLE, CL_BLACK);

    struct tm t;
    local_tm(wx.current_dt, wx.tz_offset_s, t);
    char buf[64];
    snprintf(buf, sizeof(buf), "%s, %d. %s",
             DE_WEEKDAY[weekday_idx(t)], t.tm_mday, DE_MONTH[t.tm_mon]);
    drawText(400, 54, buf, AM, F_DATE, CL_BLACK);
}

// ---------------------------------------------------------------- Today

static void draw_today(BandCanvas& c, const WeatherData& wx) {
    if (!c.touchesBand(72, 255)) return;

    // ------------- linke Haelfte -------------
    c.drawIcon(icon_find(wx.icon, 150), 20, 92);

    const int16_t text_x = 20 + 150 + 12;      // 182

    char buf[48];
    snprintf(buf, sizeof(buf), "%d", (int)lroundf(wx.temp));
    const int16_t temp_right = drawText(text_x, 106, buf, AL, F_TEMP, CL_BLACK);
    drawText((int16_t)(temp_right + 4), 105, "°C", AL, F_TEMPUNIT, CL_BLACK);

    snprintf(buf, sizeof(buf), "Gefühlt %d°", (int)lroundf(wx.feels_like));
    drawText(text_x, 208, buf, AL, F_FEELS, CL_BLACK);

    // ------------- rechte Haelfte: 2 Spalten x 4 Zeilen -------------
    char v_sunrise[8], v_sunset[8], v_wind[12], v_hum[8];
    char v_press[12], v_uvi[8], v_vis[12];
    format_hhmm(wx.sunrise, wx.tz_offset_s, v_sunrise, sizeof(v_sunrise));
    format_hhmm(wx.sunset,  wx.tz_offset_s, v_sunset,  sizeof(v_sunset));
    snprintf(v_wind,  sizeof(v_wind),  "%.1f", wx.wind);
    snprintf(v_hum,   sizeof(v_hum),   "%d",   wx.humidity);
    snprintf(v_press, sizeof(v_press), "%d",   wx.pressure);
    snprintf(v_uvi,   sizeof(v_uvi),   "%.1f", wx.uvi);
    format_visibility(wx.visibility_m, v_vis, sizeof(v_vis));

    struct GridItem { const char* icon; const char* label; const char* value; const char* unit; };
    const GridItem points[8] = {
        {"sunrise",    "Aufgang",      v_sunrise,           ""},
        {"sunset",     "Untergang",    v_sunset,            ""},
        {"wind",       "Wind",         v_wind,              "m/s"},
        {"humidity",   "Luftfeuchte",  v_hum,               "%"},
        {"pressure",   "Druck",        v_press,             "hPa"},
        {"uvi",        "UV-Index",     v_uvi,               ""},
        {"visibility", "Sicht",        v_vis,               ""},
        {"aqi",        "Luftqualität", aqi_label(wx.aqi),   ""},
    };

    const int16_t grid_x0 = 408, grid_y0 = 90;
    const int16_t cell_w  = 196, cell_h  = 40;
    const int16_t ic_size = 32;

    for (int i = 0; i < 8; i++) {
        const int16_t cx = (int16_t)(grid_x0 + (i % 2) * cell_w);
        const int16_t cy = (int16_t)(grid_y0 + (i / 2) * cell_h);

        c.drawIcon(icon_find(points[i].icon, ic_size),
                   (int16_t)(cx + 4), (int16_t)(cy + (cell_h - ic_size) / 2));

        const int16_t tx = (int16_t)(cx + 4 + ic_size + 8);
        drawText(tx, (int16_t)(cy + 7),  points[i].label, AL, F_LABEL, CL_BLACK);
        const int16_t vr = drawText(tx, (int16_t)(cy + 23), points[i].value,
                                    AL, F_VALUE, CL_BLACK);
        if (points[i].unit[0]) {
            drawText((int16_t)(vr + 3), (int16_t)(cy + 29), points[i].unit,
                     AL, F_UNIT, CL_BLACK);
        }
    }
}

// ---------------------------------------------------------------- Chart

static void draw_chart(BandCanvas& c, const WeatherData& wx) {
    if (!c.touchesBand(255, 370)) return;
    if (wx.hourly_n < 2) return;

    const int16_t x0 = 20, y0 = 258, x1 = 780, y1 = 365;
    const int16_t chart_top = (int16_t)(y0 + 8);
    const int16_t chart_bot = (int16_t)(y1 - 18);

    float tmin = wx.hourly[0].temp, tmax = wx.hourly[0].temp;
    for (uint8_t i = 1; i < wx.hourly_n; i++) {
        if (wx.hourly[i].temp < tmin) tmin = wx.hourly[i].temp;
        if (wx.hourly[i].temp > tmax) tmax = wx.hourly[i].temp;
    }
    if (tmax - tmin < 1.0f) tmax = tmin + 1.0f;

    // Y-Skala: 4 Hilfslinien. Grau gibt es nicht, also blau gepunktet.
    char buf[16];
    const int n_grid = 4;
    for (int i = 0; i < n_grid; i++) {
        const float   f  = (float)i / (float)(n_grid - 1);
        const int16_t gy = (int16_t)lroundf(chart_top + (chart_bot - chart_top) * f);
        const float   val = tmax - (tmax - tmin) * f;
        c.dottedHLine((int16_t)(x0 + 30), x1, gy, CL_BLUE);
        snprintf(buf, sizeof(buf), "%d°", (int)lroundf(val));
        drawText((int16_t)(x0 + 26), (int16_t)(gy + 2), buf, AR, F_AXIS, CL_BLACK);
    }

    const int16_t plot_x0 = (int16_t)(x0 + 35);
    const int16_t plot_x1 = x1;
    const uint8_t n = wx.hourly_n;

    int16_t px[CHART_POINTS], py[CHART_POINTS];
    for (uint8_t i = 0; i < n; i++) {
        const float f = (n > 1) ? (float)i / (float)(n - 1) : 0.0f;
        px[i] = (int16_t)lroundf(plot_x0 + (plot_x1 - plot_x0) * f);
        py[i] = (int16_t)lroundf(chart_top + (chart_bot - chart_top) *
                                 (1.0f - (wx.hourly[i].temp - tmin) / (tmax - tmin)));
    }

    for (uint8_t i = 0; i + 1 < n; i++) {          // Linienstaerke 2
        c.drawLine(px[i], py[i], px[i + 1], py[i + 1], CL_BLUE);
        c.drawLine(px[i], (int16_t)(py[i] + 1), px[i + 1], (int16_t)(py[i + 1] + 1), CL_BLUE);
    }

    for (uint8_t i = 0; i < n; i++) {
        c.fillCircle(px[i], py[i], 3, CL_BLACK);
        struct tm t;
        local_tm(wx.hourly[i].dt, wx.tz_offset_s, t);
        snprintf(buf, sizeof(buf), "%02d", t.tm_hour);
        drawText(px[i], (int16_t)(y1 - 10), buf, AM, F_AXIS, CL_BLACK);
    }
}

// ---------------------------------------------------------------- Forecast

static void draw_forecast(BandCanvas& c, const WeatherData& wx) {
    if (!c.touchesBand(370, 480)) return;
    if (wx.daily_n == 0) return;

    const int16_t fy0 = 375, fy1 = 475;
    const int16_t gap = 8;
    const int16_t n   = (int16_t)wx.daily_n;
    const int16_t box_w = (int16_t)((EPD_WIDTH - 20 - 20 - gap * (n - 1)) / n);
    const int16_t box_h = (int16_t)(fy1 - fy0);
    const int16_t ic_size = 40;

    char smax[8], smin[8];
    const char* sep = " / ";

    for (int16_t i = 0; i < n; i++) {
        const int16_t bx = (int16_t)(20 + i * (box_w + gap));
        const int16_t cx = (int16_t)(bx + box_w / 2);

        c.drawRoundRect(bx, fy0, (int16_t)(box_w + 1), (int16_t)(box_h + 1), 8, CL_BLACK);

        struct tm t;
        local_tm(wx.daily[i].dt, wx.tz_offset_s, t);
        drawText(cx, (int16_t)(fy0 + 7), DE_WEEKDAY_SHORT[weekday_idx(t)],
                 AM, F_WDAY, CL_BLACK);

        c.drawIcon(icon_find(wx.daily[i].icon, ic_size),
                   (int16_t)(cx - ic_size / 2), (int16_t)(fy0 + 28));

        // Hoechstwert rot, Tiefstwert blau — die Palette kann es, also nutzen.
        snprintf(smax, sizeof(smax), "%d°", (int)lroundf(wx.daily[i].tmax));
        snprintf(smin, sizeof(smin), "%d°", (int)lroundf(wx.daily[i].tmin));
        u8g2.setFont(F_MINMAX);
        const int16_t w_total = (int16_t)(u8g2.getUTF8Width(smax) +
                                          u8g2.getUTF8Width(sep) +
                                          u8g2.getUTF8Width(smin));
        int16_t tx = (int16_t)(cx - w_total / 2);
        tx = drawText(tx, (int16_t)(fy0 + 83), smax, AL, F_MINMAX, CL_RED);
        tx = drawText(tx, (int16_t)(fy0 + 83), sep,  AL, F_MINMAX, CL_BLACK);
        drawText(tx, (int16_t)(fy0 + 83), smin, AL, F_MINMAX, CL_BLUE);
    }
}

// ---------------------------------------------------------------- Ausgabe

bool render_and_display(const WeatherData& wx, const char* location) {
    static_assert(EPD_HEIGHT % EPD_BAND_H == 0,
                  "EPD_BAND_H muss EPD_HEIGHT ohne Rest teilen");

    BandCanvas canvas(s_band, EPD_WIDTH, EPD_HEIGHT, EPD_BAND_H);
    u8g2.begin(canvas);
    u8g2.setFontMode(1);            // transparent, kein Hintergrundkasten
    // Haelt nur bis zum naechsten setFont(), drawText() zieht es deshalb nach.
    // Zusaetzlich Weiss als Hintergrund, falls doch einmal ein Pfad im
    // Solid-Modus landet — dann bleibt es wenigstens lesbar.
    u8g2.setBackgroundColor(CL_WHITE);

    const uint32_t t_start = millis();
    EPD_7IN3E_StreamBegin();
    for (int16_t y = 0; y < EPD_HEIGHT; y += EPD_BAND_H) {
        canvas.beginBand(y);
        draw_header(canvas, wx, location);
        draw_today(canvas, wx);
        draw_chart(canvas, wx);
        draw_forecast(canvas, wx);
        EPD_7IN3E_StreamWrite(canvas.bandBuffer(), canvas.bandBytes());
    }
    Serial.printf("[render] Bild uebertragen in %lu ms, warte auf Refresh\n",
                  (unsigned long)(millis() - t_start));

    return EPD_7IN3E_StreamEnd();
}
