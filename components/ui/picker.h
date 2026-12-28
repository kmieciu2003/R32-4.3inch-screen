#pragma once
#include "app.h"
#include "lvgl.h"
#include "settings.h"

// Lista parametrów na cały ekran, z bieżącymi wartościami. done(P_COUNT): zamknięto bez wyboru.
// done jest wołane ze zdarzenia obiektu listy: nie usuwać jej w środku.
void picker_create(lv_obj_t *parent, param_t current, bool numeric_only, const settings_t *s, void (*done)(param_t));
void picker_update(const app_state_t *a);

// Wspólna siatka 4 x 3, także dla choice.c; ostatnie pole zamyka listę.
#define PICKER_CELL_H 134
lv_obj_t *picker_cell(lv_obj_t *parent, int i, bool on);
lv_obj_t *picker_name(lv_obj_t *cell, param_t p, lang_t l);
void picker_last(lv_obj_t *parent, const char *text, lv_event_cb_t cb);
