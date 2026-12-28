#pragma once
#include "lvgl.h"
#include "car.h"
#include "settings.h"

// Kolory ekranu (z PiCAN, ui/qml/Theme.qml). Podświetlenie płytki ma tylko włącz/wyłącz, więc jasność
// przyciemnia same kolory. Po theme_set trzeba zbudować ekran od nowa.
typedef enum {
  TH_BG, TH_PANEL, TH_BORDER, TH_TRACK, TH_SECONDARY, TH_LABEL, TH_TEXT,
  TH_ACCENT, TH_SERIES2, TH_COLD, TH_WARN, TH_CRIT, TH_OK_BG, TH_WARN_BG, TH_CRIT_BG, TH_COUNT
} theme_id_t;

void theme_set(bool light, int bright_pct);  // BRIGHT_MIN..100
lv_color_t theme(theme_id_t id);
lv_color_t theme_zone(zone_t z, theme_id_t normal);  // kolor strefy, w normie: normal

LV_FONT_DECLARE(inter_250)  // tylko 0-9 PRNDSM i —
LV_FONT_DECLARE(inter_104)  // 104, 92, 76: cyfry, wielkie litery i znaki z wartości
LV_FONT_DECLARE(inter_92)
LV_FONT_DECLARE(inter_76)
LV_FONT_DECLARE(inter_44)
LV_FONT_DECLARE(inter_32)
LV_FONT_DECLARE(inter_24)
LV_FONT_DECLARE(inter_20)
