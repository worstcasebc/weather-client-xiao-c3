#pragma once
/*
 * Oberflaechentexte. Die Sprache steht als UI_LANG in config.h und wird zur
 * Uebersetzungszeit ausgewaehlt — nicht benutzte Sprachen landen gar nicht
 * erst im Flash.
 *
 * Kyrillisch fehlt bewusst: die helv*-Fonts von u8g2 gibt es nur als "_te"
 * (Latin Extended). Fuer Russisch braeuchte es entweder eine der wenigen
 * kyrillischen u8g2-Schriften (anderer Schriftschnitt, feste Groessen) oder
 * eigene BDF-Fonts via bdfconv.
 *
 * Die Tabellen sind in tools/preview_layout.py gespiegelt (dict LANGS) —
 * Aenderungen hier dort nachziehen, sonst zeigt die Vorschau etwas anderes
 * als das Panel.
 */
#include "config.h"

#define LANG_DE 0
#define LANG_EN 1
#define LANG_FR 2

struct Lang {
    const char* weekday[7];        // 0 = Montag
    const char* weekday_short[7];
    const char* month[12];

    // Kopfzeile: Wochentag, Tag, Monat — die Reihenfolge ist in allen drei
    // Sprachen gleich, nur die Trennzeichen unterscheiden sich.
    const char* date_fmt;
    const char* day_first;         // Ordinalform des 1., nullptr = "1"

    const char* feels_fmt;         // "%d" = gefuehlte Temperatur
    const char* grid_label[8];     // Reihenfolge wie GridItem in render.cpp
    const char* aqi[6];            // 0 = unbekannt

    const char* moon_waxing;
    const char* moon_waning;
    const char* moon_state_fmt;    // "%s" = zu-/abnehmend, "%d" = Beleuchtung
    const char* moon_full;
    const char* moon_new;
    const char* unit_day;          // Singular
    const char* unit_days;         // Plural
    const char* today;             // wenn der Termin auf heute faellt
};

#if UI_LANG == LANG_EN

static const Lang L = {
    {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"},
    {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"},
    {"January", "February", "March", "April", "May", "June",
     "July", "August", "September", "October", "November", "December"},
    "%s, %s %s",
    nullptr,
    "Feels like %d°",
    {"Sunrise", "Sunset", "Wind", "Humidity",
     "Pressure", "UV index", "Visibility", "Air quality"},
    {"-", "Very good", "Good", "Moderate", "Poor", "Very poor"},
    "Waxing", "Waning", "%s · %d %%",
    "Full moon", "New moon",
    "day", "days", "today",
};

#elif UI_LANG == LANG_FR

static const Lang L = {
    {"lundi", "mardi", "mercredi", "jeudi", "vendredi", "samedi", "dimanche"},
    {"lun", "mar", "mer", "jeu", "ven", "sam", "dim"},
    {"janvier", "février", "mars", "avril", "mai", "juin",
     "juillet", "août", "septembre", "octobre", "novembre", "décembre"},
    "%s %s %s",
    "1er",                         // "lundi 1er août"
    "Ressenti %d°",
    {"Lever", "Coucher", "Vent", "Humidité",
     "Pression", "Indice UV", "Visibilité", "Qualité de l'air"},
    {"-", "Très bon", "Bon", "Moyen", "Mauvais", "Très mauvais"},
    "Croissante", "Décroissante", "%s · %d %%",
    "Pleine lune", "Nouvelle lune",
    "jour", "jours", "auj.",
};

#else   // LANG_DE

static const Lang L = {
    {"Montag", "Dienstag", "Mittwoch", "Donnerstag", "Freitag", "Samstag", "Sonntag"},
    {"Mo", "Di", "Mi", "Do", "Fr", "Sa", "So"},
    {"Januar", "Februar", "März", "April", "Mai", "Juni",
     "Juli", "August", "September", "Oktober", "November", "Dezember"},
    "%s, %s. %s",
    nullptr,
    "Gefühlt %d°",
    {"Aufgang", "Untergang", "Wind", "Luftfeuchte",
     "Druck", "UV-Index", "Sicht", "Luftqualität"},
    {"-", "Sehr gut", "Gut", "Mäßig", "Schlecht", "Sehr schlecht"},
    "Zunehmend", "Abnehmend", "%s · %d %%",
    "Vollmond", "Neumond",
    "Tag", "Tage", "heute",
};

#endif
