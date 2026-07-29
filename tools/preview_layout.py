#!/usr/bin/env python3
"""Rendert das Display-Bild auf dem PC — als PNG, ohne Hardware.

Spiegelt src/render.cpp: dieselben Koordinaten, dieselben u8g2-Fonts (echte
Glyphen, siehe u8g2font.py), dieselbe Icon-Quantisierung und dieselben sechs
Panelfarben. Damit laesst sich das Layout pruefen, bevor der XIAO geflasht wird.

Standort und Chart-Parameter werden aus src/config.h gelesen.

    python tools/preview_layout.py                 # Live-Daten von Open-Meteo
    python tools/preview_layout.py -o bild.png
    python tools/preview_layout.py --scale 1
"""
from __future__ import annotations

import argparse
import json
import math
import os
import re
import sys
import time
import urllib.parse
import urllib.request
from datetime import datetime, timedelta, timezone

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import convert_icons as ci          # noqa: E402  (Icon-Quantisierung teilen)
from u8g2font import FontRepo, draw_utf8, utf8_width   # noqa: E402

HERE    = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(HERE)
CONFIG_H = os.path.join(PROJECT, "src", "config.h")
FONTS_C  = os.path.join(PROJECT, ".pio", "libdeps", "seeed_xiao_esp32c3",
                        "U8g2_for_Adafruit_GFX", "src", "u8g2_fonts.c")

W, H = 800, 480

BLACK, WHITE, YELLOW, RED, BLUE, GREEN = 0x0, 0x1, 0x2, 0x3, 0x5, 0x6
RGB = {BLACK: (0, 0, 0), WHITE: (255, 255, 255), YELLOW: (255, 243, 0),
       RED: (220, 20, 20), BLUE: (30, 60, 200), GREEN: (20, 160, 60)}

# Muss mit den F_*-Defines in render.cpp uebereinstimmen.
F_TITLE    = "u8g2_font_helvB24_te"
F_DATE     = "u8g2_font_helvR14_te"
F_TEMP     = "u8g2_font_logisoso78_tn"
F_TEMPUNIT = "u8g2_font_helvB24_te"
F_FEELS    = "u8g2_font_helvR14_te"
F_LABEL    = "u8g2_font_helvR08_te"
F_VALUE    = "u8g2_font_helvB14_te"
F_UNIT     = "u8g2_font_helvR08_te"
F_AXIS     = "u8g2_font_helvR08_te"
F_WDAY     = "u8g2_font_helvB12_te"
F_MINMAX   = "u8g2_font_helvB10_te"

DE_WEEKDAY = ["Montag", "Dienstag", "Mittwoch", "Donnerstag", "Freitag",
              "Samstag", "Sonntag"]
DE_WEEKDAY_SHORT = ["Mo", "Di", "Mi", "Do", "Fr", "Sa", "So"]
DE_MONTH = ["Januar", "Februar", "März", "April", "Mai", "Juni",
            "Juli", "August", "September", "Oktober", "November", "Dezember"]

AL, AM, AR = 0, 1, 2


# ================================================================ config.h

def read_config() -> dict:
    txt = open(CONFIG_H, encoding="utf-8").read()

    def num(name, default):
        m = re.search(r'#define\s+' + name + r'\s+([-\d.]+)', txt)
        return float(m.group(1)) if m else default

    def string(name, default):
        m = re.search(r'#define\s+' + name + r'\s+"([^"]*)"', txt)
        return m.group(1) if m else default

    return {
        "lat":   num("WX_LAT", 50.30),
        "lon":   num("WX_LON", 8.27),
        "name":  string("LOCATION_NAME", "Bad Camberg"),
        "points": int(num("CHART_POINTS", 8)),
        "step":   int(num("CHART_STEP_H", 1)),
    }


# ================================================================ Leinwand

class Canvas:
    def __init__(self):
        self.px = bytearray([WHITE]) * (W * H)

    def put(self, x, y, c):
        if 0 <= x < W and 0 <= y < H:
            self.px[y * W + x] = c

    def hline(self, x, y, n, c):
        for i in range(n):
            self.put(x + i, y, c)

    def vline(self, x, y, n, c):
        for i in range(n):
            self.put(x, y + i, c)

    def dotted_hline(self, x0, x1, y, c):
        for x in range(x0, x1 + 1, 3):
            self.put(x, y, c)

    def line(self, x0, y0, x1, y1, c):
        steep = abs(y1 - y0) > abs(x1 - x0)
        if steep:
            x0, y0, x1, y1 = y0, x0, y1, x1
        if x0 > x1:
            x0, x1, y0, y1 = x1, x0, y1, y0
        dx = x1 - x0
        dy = abs(y1 - y0)
        err = dx // 2
        ystep = 1 if y0 < y1 else -1
        y = y0
        for x in range(x0, x1 + 1):
            self.put(y, x, c) if steep else self.put(x, y, c)
            err -= dy
            if err < 0:
                y += ystep
                err += dx

    def _circle_helper(self, x0, y0, r, corners, c):
        f, ddF_x, ddF_y = 1 - r, 1, -2 * r
        x, y = 0, r
        while x < y:
            if f >= 0:
                y -= 1
                ddF_y += 2
                f += ddF_y
            x += 1
            ddF_x += 2
            f += ddF_x
            if corners & 0x4:
                self.put(x0 + x, y0 + y, c); self.put(x0 + y, y0 + x, c)
            if corners & 0x2:
                self.put(x0 + x, y0 - y, c); self.put(x0 + y, y0 - x, c)
            if corners & 0x8:
                self.put(x0 - y, y0 + x, c); self.put(x0 - x, y0 + y, c)
            if corners & 0x1:
                self.put(x0 - y, y0 - x, c); self.put(x0 - x, y0 - y, c)

    def round_rect(self, x, y, w, h, r, c):
        self.hline(x + r, y, w - 2 * r, c)
        self.hline(x + r, y + h - 1, w - 2 * r, c)
        self.vline(x, y + r, h - 2 * r, c)
        self.vline(x + w - 1, y + r, h - 2 * r, c)
        self._circle_helper(x + r, y + r, r, 0x1, c)
        self._circle_helper(x + w - r - 1, y + r, r, 0x2, c)
        self._circle_helper(x + w - r - 1, y + h - r - 1, r, 0x4, c)
        self._circle_helper(x + r, y + h - r - 1, r, 0x8, c)

    def fill_circle(self, cx, cy, r, c):
        for dy in range(-r, r + 1):
            for dx in range(-r, r + 1):
                if dx * dx + dy * dy <= r * r + r:
                    self.put(cx + dx, cy + dy, c)

    def icon(self, nibbles, size, x, y):
        for row in range(size):
            base = row * size
            for col in range(size):
                n = nibbles[base + col]
                if n != ci.TRANSPARENT:
                    self.put(x + col, y + row, n)

    def to_image(self, scale: int) -> Image.Image:
        img = Image.new("RGB", (W, H))
        ip = img.load()
        for y in range(H):
            row = y * W
            for x in range(W):
                ip[x, y] = RGB[self.px[row + x]]
        if scale != 1:
            img = img.resize((W * scale, H * scale), Image.NEAREST)
        return img


# ================================================================ Text

class Text:
    def __init__(self, canvas: Canvas, repo: FontRepo):
        self.c = canvas
        self.repo = repo

    def draw(self, x, cap_top, s, anchor, font_name, color):
        """Wie drawText() in render.cpp; gibt die rechte Textkante zurueck."""
        f = self.repo.get(font_name)
        w = utf8_width(f, s)
        x0 = x if anchor == AL else (x - w // 2 if anchor == AM else x - w)
        baseline = cap_top + f.ascent_A
        draw_utf8(f, lambda px, py: self.c.put(px, py, color), x0, baseline, s)
        return x0 + w

    def width(self, s, font_name):
        return utf8_width(self.repo.get(font_name), s)


# ================================================================ Wetterdaten

WMO = {0: "01", 1: "02", 2: "03", 3: "04", 45: "50", 48: "50",
       51: "09", 53: "09", 55: "09", 56: "09", 57: "09",
       61: "10", 63: "10", 65: "10", 66: "10", 67: "10",
       71: "13", 73: "13", 75: "13", 77: "13", 85: "13", 86: "13",
       80: "09", 81: "09", 82: "09", 95: "11", 96: "11", 99: "11"}


def icon_code(wmo: int, is_day: int) -> str:
    return WMO.get(int(wmo), "01") + ("d" if int(is_day) else "n")


def aqi_band(v):
    if v is None:
        return 0
    for limit, band in ((20, 1), (40, 2), (60, 3), (80, 4)):
        if v < limit:
            return band
    return 5


def demo_weather(cfg) -> dict:
    """Kuenstlicher Worst Case: Minusgrade, laengste Beschriftungen, Nacht-Icon.
    Damit laesst sich pruefen, ob irgendwo Text ueberlaeuft."""
    base = 1767250800          # 2026-01-01 08:00 UTC
    tz = 3600
    return {
        "tz": tz,
        "current_dt": base,
        "temp": -12.4, "feels": -18.6,
        "humidity": 100, "wind": 18.7, "pressure": 1043,
        "icon": "13n", "uvi": 10.5, "visibility": 4700,
        "sunrise": base + 3600, "sunset": base + 8 * 3600,
        "hourly": [{"dt": base + i * cfg["step"] * 3600,
                    "temp": -12.4 + (i % 3) * 4.5}
                   for i in range(cfg["points"])],
        "daily": [{"dt": base + i * 86400,
                   "tmax": -8 - i, "tmin": -21 - i,
                   "icon": ["13d", "11d", "09d", "50d", "04d", "02d", "01d"][i]}
                  for i in range(7)],
        "aqi": 5,
    }


def _get(url, params):
    full = url + "?" + urllib.parse.urlencode(params)
    with urllib.request.urlopen(full, timeout=20) as r:
        return json.load(r)


def fetch_weather(cfg) -> dict:
    span = cfg["points"] * cfg["step"]
    hours = max(24, span + 2)
    j = _get("https://api.open-meteo.com/v1/forecast", {
        "latitude": cfg["lat"], "longitude": cfg["lon"],
        "timezone": "auto", "timeformat": "unixtime", "wind_speed_unit": "ms",
        "current": "temperature_2m,apparent_temperature,relative_humidity_2m,"
                   "weather_code,wind_speed_10m,surface_pressure,cloud_cover,is_day",
        "hourly": "temperature_2m,visibility,uv_index",
        "daily": "temperature_2m_max,temperature_2m_min,weather_code,sunrise,sunset",
        "forecast_days": 7, "forecast_hours": hours,
    })
    cur = j["current"]
    ht = j["hourly"]["time"]
    start = next((i for i, t in enumerate(ht) if t >= cur["time"]), 0)

    hourly = []
    for k in range(cfg["points"]):
        idx = start + k * cfg["step"]
        if idx >= len(ht):
            break
        hourly.append({"dt": ht[idx], "temp": j["hourly"]["temperature_2m"][idx]})

    d = j["daily"]
    daily = [{"dt": d["time"][i], "tmax": d["temperature_2m_max"][i],
              "tmin": d["temperature_2m_min"][i],
              "icon": icon_code(d["weather_code"][i], 1)}
             for i in range(min(7, len(d["time"])))]

    try:
        aq = _get("https://air-quality-api.open-meteo.com/v1/air-quality", {
            "latitude": cfg["lat"], "longitude": cfg["lon"],
            "current": "european_aqi", "timezone": "auto", "timeformat": "unixtime"})
        aqi = aqi_band(aq.get("current", {}).get("european_aqi"))
    except Exception:
        aqi = 0

    return {
        "tz": j.get("utc_offset_seconds", 0),
        "current_dt": cur["time"],
        "temp": cur["temperature_2m"],
        "feels": cur.get("apparent_temperature", cur["temperature_2m"]),
        "humidity": int(cur.get("relative_humidity_2m", 0)),
        "wind": cur.get("wind_speed_10m", 0.0),
        "pressure": int(round(cur.get("surface_pressure") or 0)),
        "icon": icon_code(cur["weather_code"], cur.get("is_day", 1)),
        "uvi": j["hourly"]["uv_index"][start] or 0.0,
        "visibility": int(j["hourly"]["visibility"][start] or 0),
        "sunrise": d["sunrise"][0], "sunset": d["sunset"][0],
        "hourly": hourly, "daily": daily, "aqi": aqi,
    }


# ================================================================ Layout

def local(ts, tz):
    return datetime.fromtimestamp(ts, tz=timezone(timedelta(seconds=tz)))


def fmt_visibility(m):
    if m <= 0:
        return "-"
    km = m / 1000.0
    return ">10 km" if km >= 10 else f"{km:.1f} km"


AQI_LABEL = {1: "Sehr gut", 2: "Gut", 3: "Mäßig", 4: "Schlecht", 5: "Sehr schlecht"}


def render(wx, cfg, icons):
    c = Canvas()
    repo = FontRepo(FONTS_C)
    t = Text(c, repo)
    tz = wx["tz"]

    # ---------------- Header ----------------
    t.draw(400, 16, cfg["name"], AM, F_TITLE, BLACK)
    dt = local(wx["current_dt"], tz)
    t.draw(400, 54, f"{DE_WEEKDAY[dt.weekday()]}, {dt.day}. {DE_MONTH[dt.month - 1]}",
           AM, F_DATE, BLACK)

    # ---------------- Today, linke Haelfte ----------------
    c.icon(*icons(wx["icon"], 150), 20, 92)
    text_x = 20 + 150 + 12
    temp_right = t.draw(text_x, 106, f"{round(wx['temp'])}", AL, F_TEMP, BLACK)
    t.draw(temp_right + 4, 105, "°C", AL, F_TEMPUNIT, BLACK)
    t.draw(text_x, 208, f"Gefühlt {round(wx['feels'])}°", AL, F_FEELS, BLACK)

    # ---------------- Today, Datenraster ----------------
    points = [
        ("sunrise",    "Aufgang",     local(wx["sunrise"], tz).strftime("%H:%M"), ""),
        ("sunset",     "Untergang",   local(wx["sunset"], tz).strftime("%H:%M"), ""),
        ("wind",       "Wind",        f"{wx['wind']:.1f}", "m/s"),
        ("humidity",   "Luftfeuchte", f"{wx['humidity']}", "%"),
        ("pressure",   "Druck",       f"{wx['pressure']}", "hPa"),
        ("uvi",        "UV-Index",    f"{wx['uvi']:.1f}", ""),
        ("visibility", "Sicht",       fmt_visibility(wx["visibility"]), ""),
        ("aqi",        "Luftqualität", AQI_LABEL.get(wx["aqi"], "-"), ""),
    ]
    grid_x0, grid_y0, cell_w, cell_h, ic = 408, 90, 196, 40, 32
    for i, (icon, label, value, unit) in enumerate(points):
        cx = grid_x0 + (i % 2) * cell_w
        cy = grid_y0 + (i // 2) * cell_h
        c.icon(*icons(icon, ic), cx + 4, cy + (cell_h - ic) // 2)
        tx = cx + 4 + ic + 8
        t.draw(tx, cy + 7, label, AL, F_LABEL, BLACK)
        vr = t.draw(tx, cy + 23, value, AL, F_VALUE, BLACK)
        if unit:
            t.draw(vr + 3, cy + 29, unit, AL, F_UNIT, BLACK)

    # ---------------- Chart ----------------
    pts = wx["hourly"]
    if len(pts) >= 2:
        x0, y0, x1, y1 = 20, 258, 780, 365
        top, bot = y0 + 8, y1 - 18
        temps = [p["temp"] for p in pts]
        tmin, tmax = min(temps), max(temps)
        if tmax - tmin < 1:
            tmax = tmin + 1
        for i in range(4):
            f = i / 3
            gy = round(top + (bot - top) * f)
            val = tmax - (tmax - tmin) * f
            c.dotted_hline(x0 + 30, x1, gy, BLUE)
            t.draw(x0 + 26, gy + 2, f"{round(val)}°", AR, F_AXIS, BLACK)

        plot_x0, plot_x1, n = x0 + 35, x1, len(pts)
        coords = []
        for i, p in enumerate(pts):
            f = i / (n - 1)
            px = round(plot_x0 + (plot_x1 - plot_x0) * f)
            py = round(top + (bot - top) * (1 - (p["temp"] - tmin) / (tmax - tmin)))
            coords.append((px, py))
        for i in range(n - 1):
            c.line(*coords[i], *coords[i + 1], BLUE)
            c.line(coords[i][0], coords[i][1] + 1,
                   coords[i + 1][0], coords[i + 1][1] + 1, BLUE)
        for (px, py), p in zip(coords, pts):
            c.fill_circle(px, py, 3, BLACK)
            t.draw(px, y1 - 10, local(p["dt"], tz).strftime("%H"), AM, F_AXIS, BLACK)

    # ---------------- Forecast ----------------
    days = wx["daily"]
    if days:
        fy0, fy1, gap, ic = 375, 475, 8, 40
        n = len(days)
        box_w = (W - 20 - 20 - gap * (n - 1)) // n
        box_h = fy1 - fy0
        for i, dy in enumerate(days):
            bx = 20 + i * (box_w + gap)
            cx = bx + box_w // 2
            c.round_rect(bx, fy0, box_w + 1, box_h + 1, 8, BLACK)
            wd = local(dy["dt"], tz).weekday()
            t.draw(cx, fy0 + 7, DE_WEEKDAY_SHORT[wd], AM, F_WDAY, BLACK)
            c.icon(*icons(dy["icon"], ic), cx - ic // 2, fy0 + 28)
            smax, sep, smin = f"{round(dy['tmax'])}°", " / ", f"{round(dy['tmin'])}°"
            total = (t.width(smax, F_MINMAX) + t.width(sep, F_MINMAX)
                     + t.width(smin, F_MINMAX))
            tx = cx - total // 2
            tx = t.draw(tx, fy0 + 83, smax, AL, F_MINMAX, RED)
            tx = t.draw(tx, fy0 + 83, sep, AL, F_MINMAX, BLACK)
            t.draw(tx, fy0 + 83, smin, AL, F_MINMAX, BLUE)

    return c


# ================================================================ main

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-o", "--out", default=os.path.join(PROJECT, "preview.png"))
    ap.add_argument("--scale", type=int, default=1)
    ap.add_argument("--icons", default=ci.DEFAULT_SRC)
    ap.add_argument("--demo", action="store_true",
                    help="ohne Netz, mit Extremwerten (Minusgrade, lange Texte)")
    args = ap.parse_args()

    cfg = read_config()
    print(f"Standort {cfg['name']} ({cfg['lat']}, {cfg['lon']}), "
          f"Chart {cfg['points']}x{cfg['step']} h")

    wx = demo_weather(cfg) if args.demo else fetch_weather(cfg)
    print(f"  {wx['temp']:.1f} °C, Icon {wx['icon']}, {len(wx['daily'])} Tage")

    cache = {}

    def icons(name, size):
        key = (name, size)
        if key not in cache:
            path = None
            for cand in ci.icon_candidates(name):
                p = os.path.join(args.icons, cand + ".png")
                if os.path.exists(p):
                    path = p
                    break
            if path is None:
                raise FileNotFoundError(f"kein Icon fuer {name}")
            nib, w, h = ci.quantize_icon(path, size)
            cache[key] = (nib, size)
        return cache[key]

    t0 = time.time()
    canvas = render(wx, cfg, icons)
    canvas.to_image(args.scale).save(args.out)
    print(f"{args.out} geschrieben ({time.time() - t0:.1f} s)")


if __name__ == "__main__":
    main()
