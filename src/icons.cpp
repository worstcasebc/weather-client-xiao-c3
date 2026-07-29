#include "icons.h"
#include <string.h>

static const Icon* lookup(const char* name, uint16_t size) {
    for (uint16_t i = 0; i < ICON_TABLE_LEN; i++) {
        if (ICON_TABLE[i].size == size && strcmp(ICON_TABLE[i].name, name) == 0) {
            return &ICON_TABLE[i];
        }
    }
    return nullptr;
}

const Icon* icon_find(const char* name, uint16_t size) {
    if (!name || !name[0]) name = "01d";

    if (const Icon* ic = lookup(name, size)) return ic;

    // Nachtvariante ohne eigenes Bild -> Tagvariante versuchen (04n -> 04d)
    size_t n = strlen(name);
    if (n >= 2 && n < 8 && name[n - 1] == 'n') {
        char day[8];
        memcpy(day, name, n);
        day[n - 1] = 'd';
        day[n]     = '\0';
        if (const Icon* ic = lookup(day, size)) return ic;
    }

    return lookup("01d", size);
}
