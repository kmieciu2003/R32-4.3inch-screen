#pragma once
#include "app.h"
#include "lvgl.h"

// Lista parametrów na cały ekran, z bieżącymi wartościami. done(P_COUNT): zamknięto bez wyboru.
// done jest wołane ze zdarzenia obiektu listy: nie usuwać jej w środku.
void picker_create(lv_obj_t *parent, param_t current, bool numeric_only, lang_t l, void (*done)(param_t));
void picker_update(const app_state_t *a);
