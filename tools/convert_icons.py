#!/usr/bin/env python3
"""Konvertiert die PNG-Icons des alten Server-Projekts in 4-bpp-C-Arrays.

Jedes Icon wird auf die im Layout benoetigten Groessen skaliert und *ohne
Dithering* auf die sechs Spectra-6-Farben reduziert. Pro Pixel ein Nibble:

    0x0 schwarz  0x1 weiss  0x2 gelb  0x3 rot  0x5 blau  0x6 gruen
    0xF transparent (Alpha < ALPHA_CUTOFF)

Die Nibble-Werte sind bereits die Hardware-Codes des EPD, es findet zur
Laufzeit also keine Palettenumrechnung mehr statt.

Farbzuordnung: nicht "naechste Farbe" (die hellblauen Wolken der Icons
wuerden auf Weiss kippen und auf weissem Grund verschwinden), sondern
*farbtonerhaltend* — der Buntton entscheidet, die Helligkeit nur bei
unbunten Pixeln. Anschliessend bekommt jede Farbgrenze eine 1 px starke
schwarze Kontur, damit sich ueberlappende Flaechen auch bei 40 px noch
trennen.

Aufruf (aus weather-client-xiao-c3/):
    python tools/convert_icons.py
Zusaetzlich:
    --preview out.png   Kontrollbild aller konvertierten Icons schreiben
"""
from __future__ import annotations

import argparse
import colorsys
import os
import sys
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(HERE)
DEFAULT_SRC = os.path.normpath(
    os.path.join(PROJECT, "..", "weather-server-rpi", "assets", "icons")
)
OUT_DIR = os.path.join(PROJECT, "src")

ALPHA_CUTOFF = 100
TRANSPARENT = 0xF

# (Hardware-Nibble, RGB) — exakt die Farben, die das Spectra-6-Panel darstellt.
PALETTE = [
    (0x0, (0, 0, 0)),
    (0x1, (255, 255, 255)),
    (0x2, (255, 243, 0)),
    (0x3, (220, 20, 20)),
    (0x5, (30, 60, 200)),
    (0x6, (20, 160, 60)),
]

# Groessen laut Layout: 150 = aktuelles Wetter, 40 = Tagesvorhersage,
# 32 = Datenraster rechts oben.
WEATHER_ICONS = ["01d", "01n", "02d", "02n", "03d", "04d",
                 "09d", "10d", "10n", "11d", "13d", "50d"]
WEATHER_SIZES = [150, 40]

UI_ICONS = ["sunrise", "sunset", "wind", "humidity",
            "pressure", "uvi", "visibility", "aqi"]
UI_SIZES = [32]


def icon_candidates(name: str):
    """Fallback-Kette wie icon_find() in der Firmware: exakte Variante,
    dann das Tag-Pendant einer Nachtvariante, zuletzt die Sonne."""
    out = []
    if name in WEATHER_ICONS or name in UI_ICONS:
        out.append(name)
    if name.endswith("n"):
        day = name[:-1] + "d"
        if day in WEATHER_ICONS:
            out.append(day)
    out.append("01d")
    return out


# ---------------------------------------------------------------- Farbzuordnung

BLACK, WHITE, YELLOW, RED, BLUE, GREEN = 0x0, 0x1, 0x2, 0x3, 0x5, 0x6

# Referenz-Bunttoene der vier farbigen Panel-Farben (HSV-Winkel in Grad).
HUE_ANCHORS = [(YELLOW, 55.0), (RED, 5.0), (GREEN, 130.0), (BLUE, 220.0)]

SAT_MIN = 0.15   # darunter gilt der Pixel als unbunt
VAL_DARK = 0.22  # sehr dunkle bunte Pixel werden schwarz
VAL_GREY = 0.55  # unbunt: darunter schwarz, darueber weiss


def classify(r: int, g: int, b: int) -> int:
    """RGB -> Panel-Nibble, farbtonerhaltend und ohne Dithering."""
    h, s, v = colorsys.rgb_to_hsv(r / 255.0, g / 255.0, b / 255.0)
    if s < SAT_MIN:
        return BLACK if v < VAL_GREY else WHITE
    if v < VAL_DARK:
        return BLACK
    hd = h * 360.0
    best, best_d = BLUE, None
    for nib, anchor in HUE_ANCHORS:
        d = abs(hd - anchor)
        d = min(d, 360.0 - d)
        if best_d is None or d < best_d:
            best, best_d = nib, d
    return best


# ---------------------------------------------------------------- Konvertierung

def quantize_icon(path: str, size: int):
    """PNG -> (nibbles, w, h). nibbles ist eine Liste size*size mit 0x0..0x6/0xF."""
    im = Image.open(path).convert("RGBA").resize((size, size), Image.LANCZOS)
    px = im.load()
    flat = [TRANSPARENT] * (size * size)
    for y in range(size):
        row = y * size
        for x in range(size):
            r, g, b, a = px[x, y]
            if a < ALPHA_CUTOFF:
                continue
            if a < 255:  # Rest ueber Weiss komponieren, das Panel ist weiss
                f = a / 255.0
                r = int(round(r * f + 255 * (1 - f)))
                g = int(round(g * f + 255 * (1 - f)))
                b = int(round(b * f + 255 * (1 - f)))
            flat[row + x] = classify(r, g, b)
    return outline(flat, size), size, size


def outline(flat, size: int):
    """Jede Grenze zwischen zwei Farbflaechen (und die Silhouette) schwarz ziehen."""
    out = list(flat)
    for y in range(size):
        row = y * size
        for x in range(size):
            c = flat[row + x]
            if c == TRANSPARENT or c == BLACK:
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                nx, ny = x + dx, y + dy
                if 0 <= nx < size and 0 <= ny < size:
                    n = flat[ny * size + nx]
                else:
                    n = TRANSPARENT
                if n != c:
                    out[row + x] = BLACK
                    break
    return out


def pack_nibbles(nibbles, w: int, h: int) -> bytes:
    """Zwei Pixel pro Byte, linkes Pixel im High-Nibble (wie das EPD-Format)."""
    if w % 2:
        raise ValueError("Icon-Breite muss gerade sein")
    buf = bytearray(w * h // 2)
    i = 0
    for y in range(h):
        row = y * w
        for x in range(0, w, 2):
            buf[i] = ((nibbles[row + x] & 0xF) << 4) | (nibbles[row + x + 1] & 0xF)
            i += 1
    return bytes(buf)


def c_array(name: str, data: bytes) -> str:
    lines = [f"const uint8_t {name}[] PROGMEM = {{"]
    for off in range(0, len(data), 16):
        chunk = ", ".join(f"0x{b:02X}" for b in data[off:off + 16])
        lines.append(f"    {chunk},")
    lines.append("};")
    return "\n".join(lines)


def preview_image(entries, path: str):
    """Kontrollbild: alle konvertierten Icons auf weissem Grund."""
    rgb_of = {nib: rgb for nib, rgb in PALETTE}
    cols = 6
    cell = 160
    rows = (len(entries) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * cell, rows * cell), (255, 255, 255))
    for idx, (_name, _size, w, h, nibbles) in enumerate(entries):
        tile = Image.new("RGB", (w, h), (255, 255, 255))
        tp = tile.load()
        for y in range(h):
            for x in range(w):
                n = nibbles[y * w + x]
                if n != TRANSPARENT:
                    tp[x, y] = rgb_of[n]
        cx = (idx % cols) * cell + (cell - w) // 2
        cy = (idx // cols) * cell + (cell - h) // 2
        sheet.paste(tile, (max(cx, 0), max(cy, 0)))
    sheet.save(path)
    print(f"preview -> {path}")


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--src", default=DEFAULT_SRC, help="Verzeichnis mit den PNGs")
    ap.add_argument("--out", default=OUT_DIR, help="Zielverzeichnis fuer icons_data.cpp")
    ap.add_argument("--preview", help="Optionales Kontrollbild (PNG)")
    args = ap.parse_args()

    if not os.path.isdir(args.src):
        print(f"Icon-Verzeichnis nicht gefunden: {args.src}", file=sys.stderr)
        return 1

    jobs = [(c, s) for c in WEATHER_ICONS for s in WEATHER_SIZES]
    jobs += [(c, s) for c in UI_ICONS for s in UI_SIZES]

    entries = []
    for code, size in jobs:
        png = os.path.join(args.src, f"{code}.png")
        if not os.path.exists(png):
            print(f"fehlt: {png}", file=sys.stderr)
            return 1
        nibbles, w, h = quantize_icon(png, size)
        entries.append((code, size, w, h, nibbles))
        print(f"{code} @ {size}px -> {w * h // 2} Bytes")

    body = [
        "// AUTOGENERIERT von tools/convert_icons.py — nicht von Hand aendern.",
        "#include \"icons.h\"",
        "",
    ]
    total = 0
    for code, size, w, h, nibbles in entries:
        sym = f"ICON_{code}_{size}".replace("-", "_")
        data = pack_nibbles(nibbles, w, h)
        total += len(data)
        body.append(c_array(sym, data))
        body.append("")

    body.append("const Icon ICON_TABLE[] = {")
    for code, size, w, h, _ in entries:
        sym = f"ICON_{code}_{size}".replace("-", "_")
        body.append(f'    {{ "{code}", {size}, {w}, {h}, {sym} }},')
    body.append("};")
    body.append("")
    body.append(f"const uint16_t ICON_TABLE_LEN = {len(entries)};")
    body.append("")

    out_path = os.path.join(args.out, "icons_data.cpp")
    with open(out_path, "w", encoding="utf-8") as fh:
        fh.write("\n".join(body))
    print(f"\n{len(entries)} Icons, {total / 1024:.1f} KiB Flash -> {out_path}")

    if args.preview:
        preview_image(entries, args.preview)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
