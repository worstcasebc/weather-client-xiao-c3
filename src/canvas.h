#pragma once
#include <Adafruit_GFX.h>
#include "icons.h"

/** Farbcodes des Spectra-6-Panels — identisch mit den Nibbles im Bildspeicher. */
enum : uint16_t {
    CL_BLACK  = 0x0,
    CL_WHITE  = 0x1,
    CL_YELLOW = 0x2,
    CL_RED    = 0x3,
    CL_BLUE   = 0x5,
    CL_GREEN  = 0x6,
};

/**
 * Zeichenflaeche, die immer nur einen waagerechten Streifen des Bildes im RAM
 * haelt. Nach aussen verhaelt sie sich wie ein volles 800x480-Adafruit_GFX-
 * Display: alle Zeichenbefehle rechnen in absoluten Bildkoordinaten, Pixel
 * ausserhalb des aktuellen Bandes werden verworfen.
 *
 * Damit kostet der Bildaufbau EPD_WIDTH * EPD_BAND_H / 2 Bytes statt der
 * 192 KB eines vollen Framebuffers — auf dem ESP32-C3 (400 KB SRAM, kein
 * PSRAM) ist das der entscheidende Unterschied.
 */
class BandCanvas : public Adafruit_GFX {
public:
    BandCanvas(uint8_t* buf, int16_t w, int16_t h, int16_t bandH);

    /** Naechstes Band beginnen: Offset setzen und auf Weiss loeschen. */
    void beginBand(int16_t yTop);

    void drawPixel(int16_t x, int16_t y, uint16_t color) override;

    /** Icon mit Transparenz zeichnen (x, y = linke obere Ecke, absolut). */
    void drawIcon(const Icon* ic, int16_t x, int16_t y);

    /** Gepunktete waagerechte Linie — Ersatz fuer die grauen Chart-Hilfslinien. */
    void dottedHLine(int16_t x0, int16_t x1, int16_t y, uint16_t color);

    const uint8_t* bandBuffer() const { return _buf; }
    size_t         bandBytes()  const { return (size_t)_w * _bandH / 2; }
    int16_t        bandTop()    const { return _yTop; }
    int16_t        bandBottom() const { return _yTop + _bandH; }

    /** true, wenn [y0, y1) das aktuelle Band ueberhaupt schneidet. */
    bool touchesBand(int16_t y0, int16_t y1) const {
        return y1 > _yTop && y0 < _yTop + _bandH;
    }

private:
    uint8_t* _buf;
    int16_t  _w, _bandH, _yTop;
};
