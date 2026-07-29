"""Minimaler u8g2-Font-Decoder in Python.

Liest die Fontarrays aus u8g2_fonts.c der Bibliothek U8g2_for_Adafruit_GFX und
rendert Glyphen exakt so, wie es die Firmware auf dem ESP32 tut. Damit zeigt
tools/preview_layout.py wirklich das Bild, das spaeter auf dem Panel steht,
und nicht nur eine Annaeherung mit einer Desktop-Schrift.

Portiert aus U8g2_for_Adafruit_GFX.cpp (u8g2_font_decode_glyph,
u8g2_font_decode_len, u8g2_font_get_glyph_data, getUTF8Width).
"""
from __future__ import annotations

import os
import re

_ESC = {'n': 10, 't': 9, 'r': 13, '\\': 92, '"': 34, "'": 39,
        'a': 7, 'b': 8, 'f': 12, 'v': 11, '?': 63}


def _unescape(lit: str) -> bytes:
    out = bytearray()
    i = 0
    n = len(lit)
    while i < n:
        c = lit[i]
        if c != '\\':
            out.append(ord(c))
            i += 1
            continue
        nxt = lit[i + 1]
        if nxt == 'x':
            j = i + 2
            h = ''
            while j < n and len(h) < 2 and lit[j] in '0123456789abcdefABCDEF':
                h += lit[j]
                j += 1
            out.append(int(h, 16))
            i = j
        elif nxt in '01234567':
            j = i + 1
            o = ''
            while j < n and len(o) < 3 and lit[j] in '01234567':
                o += lit[j]
                j += 1
            out.append(int(o, 8) & 0xFF)
            i = j
        else:
            out.append(_ESC.get(nxt, ord(nxt)))
            i += 2
    return bytes(out)


class FontRepo:
    """Laedt einzelne Fonts on demand aus u8g2_fonts.c."""

    def __init__(self, path: str):
        if not os.path.exists(path):
            raise FileNotFoundError(
                f"u8g2_fonts.c nicht gefunden: {path}\n"
                "Erst 'pio pkg install' im Projekt ausfuehren.")
        with open(path, 'r', encoding='utf-8', errors='replace') as fh:
            self._text = fh.read()
        self._cache: dict = {}

    def get(self, name: str) -> "U8g2Font":
        if name in self._cache:
            return self._cache[name]
        m = re.search(
            r'const uint8_t ' + re.escape(name) + r'\[\d*\][^=;]*=\s*'
            r'((?:\s*"(?:[^"\\]|\\.)*")+)\s*;', self._text, re.S)
        if not m:
            raise KeyError(f"Font {name} nicht in u8g2_fonts.c")
        parts = re.findall(r'"((?:[^"\\]|\\.)*)"', m.group(1), re.S)
        font = U8g2Font(name, b''.join(_unescape(p) for p in parts))
        self._cache[name] = font
        return font


def _s8(v: int) -> int:
    return v - 256 if v > 127 else v


class _BitReader:
    __slots__ = ('data', 'pos', 'bit')

    def __init__(self, data: bytes, pos: int):
        self.data = data
        self.pos = pos
        self.bit = 0

    def unsigned(self, cnt: int) -> int:
        val = self.data[self.pos]
        val >>= self.bit
        end = self.bit + cnt
        if end >= 8:
            val |= self.data[self.pos + 1] << (8 - self.bit)
            self.pos += 1
            end -= 8
        self.bit = end
        return val & ((1 << cnt) - 1)

    def signed(self, cnt: int) -> int:
        return self.unsigned(cnt) - (1 << (cnt - 1))


class U8g2Font:
    """Ein einzelner u8g2-Font: Kopfdaten, Glyphensuche, Rasterung."""

    HEADER = 23

    def __init__(self, name: str, data: bytes):
        self.name = name
        # Der Bitleser schaut immer ein Byte voraus — hinten etwas Luft lassen.
        self.d = data + b"\x00\x00\x00\x00"
        d = data
        self.bits_w      = d[4]
        self.bits_h      = d[5]
        self.bits_x      = d[6]
        self.bits_y      = d[7]
        self.bits_dx     = d[8]
        self.bits_0      = d[2]
        self.bits_1      = d[3]
        self.ascent_A    = _s8(d[13])   # Versalhoehe = getFontAscent()
        self.descent_g   = _s8(d[14])
        self.start_upper = (d[17] << 8) | d[18]
        self.start_lower = (d[19] << 8) | d[20]
        self._glyphs: dict = {}

    # -------------------------------------------------- Glyphensuche
    def _glyph_offset(self, enc: int):
        if enc in self._glyphs:
            return self._glyphs[enc]
        if enc > 255:
            self._glyphs[enc] = None      # Unicode-Tabelle brauchen wir nicht
            return None
        p = self.HEADER
        if enc >= ord('a'):
            p += self.start_lower
        elif enc >= ord('A'):
            p += self.start_upper
        d = self.d
        while True:
            if p + 1 >= len(d) or d[p + 1] == 0:
                self._glyphs[enc] = None
                return None
            if d[p] == enc:
                self._glyphs[enc] = p + 2
                return p + 2
            p += d[p + 1]

    def has(self, enc: int) -> bool:
        return self._glyph_offset(enc) is not None

    # -------------------------------------------------- Rasterung
    def _decode(self, enc: int):
        """-> (delta_x, glyph_width, x_off, pixels) mit pixels relativ zur
        Baseline/Startposition als Liste (dx, dy, laenge)."""
        off = self._glyph_offset(enc)
        if off is None:
            return None
        r = _BitReader(self.d, off)
        gw = r.unsigned(self.bits_w)
        gh = r.unsigned(self.bits_h)
        x = r.signed(self.bits_x)
        y = r.signed(self.bits_y)
        dx = r.signed(self.bits_dx)

        runs = []
        if gw > 0:
            ox, oy = x, -(gh + y)
            lx = ly = 0
            while True:
                a = r.unsigned(self.bits_0)
                b = r.unsigned(self.bits_1)
                while True:
                    for length, fg in ((a, False), (b, True)):
                        cnt = length
                        while True:
                            rem = gw - lx
                            cur = cnt if cnt < rem else rem
                            if cur > 0 and fg:
                                runs.append((ox + lx, oy + ly, cur))
                            if cnt < rem:
                                break
                            cnt -= rem
                            lx = 0
                            ly += 1
                        lx += cnt
                    if r.unsigned(1) == 0:
                        break
                if ly >= gh:
                    break
        return dx, gw, x, runs

    def draw_glyph(self, put, gx: int, gy: int, enc: int) -> int:
        """Zeichnet die Glyphe mit Baseline (gx, gy). put(x, y) je Pixel."""
        got = self._decode(enc)
        if got is None:
            return 0
        dx, gw, _xo, runs = got
        for rx, ry, ln in runs:
            for k in range(ln):
                put(gx + rx + k, gy + ry)
        return dx

    def glyph_width(self, enc: int):
        got = self._decode(enc)
        if got is None:
            return None
        dx, gw, xo, _ = got
        return dx, gw, xo


def _codepoints(s: str):
    return [ord(ch) for ch in s]


def utf8_width(font: U8g2Font, s: str) -> int:
    """Bildet U8G2_FOR_ADAFRUIT_GFX::getUTF8Width nach."""
    w = 0
    dx = 0
    gw = 0
    xo = 0
    for cp in _codepoints(s):
        got = font.glyph_width(cp)
        if got is None:
            dx = 0          # wie u8g2_GetGlyphWidth: fehlende Glyphe -> 0
            continue
        dx, gw, xo = got
        w += dx
    if gw != 0:
        w -= dx
        w += gw
        w += xo
    return w


def draw_utf8(font: U8g2Font, put, x: int, y: int, s: str) -> int:
    """Bildet drawUTF8 nach; (x, y) ist die Baseline links."""
    for cp in _codepoints(s):
        x += font.draw_glyph(put, x, y, cp)
    return x
