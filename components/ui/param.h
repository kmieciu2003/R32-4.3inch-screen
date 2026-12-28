#pragma once
#include "app.h"
#include "lvgl.h"
#include "settings.h"

// Ustawienia jednego parametru: czy jest na liście wyboru i jego progi. Otwierane z choice.h.
void param_create(lv_obj_t *parent, settings_t *s, param_t p, void (*changed)(void), void (*done)(void));
void param_update(const app_state_t *a);
