#pragma once
#include <Arduino.h>
#include <time.h>

/**
 * Mondphase zu einem Zeitpunkt. Alles rein gerechnet — Open-Meteo liefert
 * keine Mondphase, und ein zweiter API-Aufruf waere dafuer Verschwendung.
 */
struct MoonPhase {
    float elongation;    // 0..360 Grad: 0 = Neumond, 90 = erstes Viertel,
                         // 180 = Vollmond, 270 = letztes Viertel
    float illumination;  // 0..1, beleuchteter Anteil der sichtbaren Scheibe
    bool  waxing;        // true = zunehmend (Elongation < 180)
    float days_to_full;  // Tage bis zum naechsten Vollmond
    float days_to_new;   // Tage bis zum naechsten Neumond
};

void moon_phase(time_t utc, MoonPhase& out);
