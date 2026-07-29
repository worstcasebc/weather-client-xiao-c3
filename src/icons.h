#pragma once
#include <Arduino.h>

/**
 * Ein Icon liegt als 4-bpp-Bitmap im Flash: zwei Pixel je Byte, linkes Pixel
 * im High-Nibble. Die Nibble-Werte sind bereits die Hardware-Farbcodes des
 * Spectra-6-Panels; 0xF bedeutet transparent.
 *
 * Erzeugt von tools/convert_icons.py aus den PNGs des alten Server-Projekts.
 */
struct Icon {
    const char*    name;   // "01d", "sunrise", ...
    uint16_t       size;   // 150 | 40 | 32
    uint16_t       w, h;
    const uint8_t* data;
};

extern const Icon     ICON_TABLE[];
extern const uint16_t ICON_TABLE_LEN;

/**
 * Icon suchen. Reihenfolge wie im alten Renderer: exakte Variante, dann das
 * Tag-Pendant einer Nachtvariante (04n -> 04d), zuletzt die Sonne als Notnagel.
 * Gibt nie nullptr zurueck, solange "01d" in der Groesse existiert.
 */
const Icon* icon_find(const char* name, uint16_t size);
