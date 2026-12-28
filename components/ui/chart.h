#pragma once
#include "app.h"
#include "history.h"
#include "lvgl.h"
#include "settings.h"

// Strona Wykres (jak w PiCAN): dwie wartości z ostatnich 10 minut albo krócej (+ i −)
// między kafelkami. Kafelki są pod wykresem: lewy ma skalę po lewej i progi
// kreskowane, prawy skalę po prawej i progi kropkowane.
#define PLOT_X 64
#define PLOT_Y 26
#define PLOT_W 672
#define PLOT_H 313

void chart_create(lv_obj_t *parent, const settings_t *s, const history_t *h, void (*on_tap)(int slot));
void chart_update(const app_state_t *a, int added);  // added: bity HISTORY_* z tego obiegu
extern int chart_zoom;  // indeks ZOOM; zostaje przy zmianie strony, po włączeniu 10 min
