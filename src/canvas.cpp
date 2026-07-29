#include "canvas.h"
#include <string.h>

static const uint8_t ICON_TRANSPARENT = 0xF;

BandCanvas::BandCanvas(uint8_t* buf, int16_t w, int16_t h, int16_t bandH)
    : Adafruit_GFX(w, h), _buf(buf), _w(w), _bandH(bandH), _yTop(0) {}

void BandCanvas::beginBand(int16_t yTop) {
    _yTop = yTop;
    memset(_buf, (CL_WHITE << 4) | CL_WHITE, bandBytes());
}

void BandCanvas::drawPixel(int16_t x, int16_t y, uint16_t color) {
    if (x < 0 || x >= _w) return;
    const int16_t by = y - _yTop;
    if (by < 0 || by >= _bandH) return;

    const size_t idx = (size_t)by * (_w / 2) + (size_t)(x >> 1);
    const uint8_t v  = (uint8_t)(color & 0x0F);
    if (x & 1) {
        _buf[idx] = (uint8_t)((_buf[idx] & 0xF0) | v);
    } else {
        _buf[idx] = (uint8_t)((_buf[idx] & 0x0F) | (v << 4));
    }
}

void BandCanvas::drawIcon(const Icon* ic, int16_t x, int16_t y) {
    if (!ic) return;

    // Nur die Zeilen anfassen, die im aktuellen Band liegen.
    int16_t row0 = _yTop - y;
    int16_t row1 = _yTop + _bandH - y;
    if (row0 < 0) row0 = 0;
    if (row1 > (int16_t)ic->h) row1 = (int16_t)ic->h;
    if (row0 >= row1) return;

    const uint16_t stride = ic->w / 2;
    for (int16_t r = row0; r < row1; r++) {
        const uint8_t* src = ic->data + (size_t)r * stride;
        for (uint16_t c = 0; c < stride; c++) {
            const uint8_t b  = pgm_read_byte(src + c);
            const uint8_t hi = (uint8_t)(b >> 4);
            const uint8_t lo = (uint8_t)(b & 0x0F);
            if (hi != ICON_TRANSPARENT) drawPixel(x + c * 2,     y + r, hi);
            if (lo != ICON_TRANSPARENT) drawPixel(x + c * 2 + 1, y + r, lo);
        }
    }
}

void BandCanvas::dottedHLine(int16_t x0, int16_t x1, int16_t y, uint16_t color) {
    for (int16_t x = x0; x <= x1; x += 3) {
        drawPixel(x, y, color);
    }
}
