#pragma once
#include "app.h"
#include "history.h"
#include "lvgl.h"
#include "settings.h"

// Strona Wykres (jak w PiCAN): dwie wartości z ostatnich 10 minut. Lewy kafelek ma skalę po lewej i progi
// kreskowane, prawy skalę po prawej i progi kropkowane.
#define PLOT_X 232
#define PLOT_Y 24
#define PLOT_W 336
#define PLOT_H 392

void chart_create(lv_obj_t *parent, const settings_t *s, const history_t *h, void (*on_tap)(int slot));
void chart_update(const app_state_t *a, bool new_sample);
