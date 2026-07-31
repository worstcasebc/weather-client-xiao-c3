/*
 * Mondphase aus der Elongation, also dem Abstand der ekliptikalen Laengen von
 * Mond und Sonne. 0 Grad = Neumond, 180 Grad = Vollmond.
 *
 * Die reine Mittelwertrechnung (Alter seit einem bekannten Neumond modulo
 * 29,53 Tagen) liegt bis zu 0,6 Tage daneben — das faellt bei "Vollmond in
 * 6 Tagen" auf. Deshalb hier die gekuerzten Reihen aus Meeus, Kapitel 25
 * (Sonne) und 47 (Mond): die groessten Stoerungsglieder genuegen fuer eine
 * Elongation auf etwa 0,2 Grad genau, das sind rund 20 Minuten im Termin.
 *
 * Der C3 hat keine FPU, alles laeuft in Software — bei einem Durchlauf pro
 * Stunde neben einem 30-Sekunden-Refresh ist das nicht messbar.
 */
#include "moon.h"

#include <math.h>

static const double DEG     = 0.017453292519943295;
static const double SYNODIC = 29.530588853;          // mittlerer Mondmonat

/** Elongation in Grad (0..360) zum Julianischen Datum jd. */
static float elongation_at(double jd) {
    const double d = jd - 2451545.0;                 // Tage seit J2000.0

    const double Ms = (357.5291 +  0.98560028 * d) * DEG;   // Anomalie Sonne
    const double Ls =  280.4665 +  0.98564736 * d;          // Laenge Sonne
    const double Mm = (134.9634 + 13.06499295 * d) * DEG;   // Anomalie Mond
    const double Lm =  218.3165 + 13.17639648 * d;          // Laenge Mond
    const double Dm = (297.8502 + 12.19074912 * d) * DEG;   // mittlere Elongation

    const double lam_s = Ls + 1.9146 * sin(Ms) + 0.0200 * sin(2 * Ms);

    const double lam_m = Lm
        + 6.289 * sin(Mm)
        - 1.274 * sin(2 * Dm - Mm)
        + 0.658 * sin(2 * Dm)
        - 0.186 * sin(Ms)
        - 0.059 * sin(2 * Mm - 2 * Dm)
        - 0.057 * sin(Mm - 2 * Dm + Ms)
        + 0.053 * sin(Mm + 2 * Dm)
        + 0.046 * sin(2 * Dm - Ms)
        + 0.041 * sin(Mm - Ms)
        - 0.035 * sin(Dm)
        - 0.031 * sin(Mm + Ms);

    double e = fmod(lam_m - lam_s, 360.0);
    if (e < 0.0) e += 360.0;
    return (float)e;
}

/**
 * Tage bis die Elongation das naechste Mal target erreicht. Erste Schaetzung
 * ueber die mittlere Rate, danach drei Newton-Schritte — die tatsaechliche
 * Rate schwankt um rund 15 %, ohne Nachfuehrung waere der Termin bis zu einen
 * halben Tag daneben.
 */
static float days_until(double jd, float target) {
    const float rate = (float)(360.0 / SYNODIC);     // ~12,19 Grad pro Tag

    float dt = fmodf(target - elongation_at(jd) + 360.0f, 360.0f) / rate;
    for (int i = 0; i < 3; i++) {
        // Kuerzester Weg zum Ziel, damit der Schritt nicht um eine ganze
        // Umdrehung springt, wenn wir knapp darueber hinausgeschossen sind.
        const float diff = fmodf(target - elongation_at(jd + dt) + 540.0f, 360.0f) - 180.0f;
        dt += diff / rate;
    }
    return dt < 0.0f ? 0.0f : dt;
}

void moon_phase(time_t utc, MoonPhase& out) {
    const double jd = (double)utc / 86400.0 + 2440587.5;

    out.elongation   = elongation_at(jd);
    out.illumination = (float)((1.0 - cos(out.elongation * DEG)) * 0.5);
    out.waxing       = out.elongation < 180.0f;
    out.days_to_full = days_until(jd, 180.0f);
    out.days_to_new  = days_until(jd,   0.0f);
}
