#pragma once
#include "car.h"
#include "lvgl.h"
#include "settings.h"

// Lista wszystkich parametrów otwierana z ustawień; dotknięty otwiera swoje ustawienia (param.h).
// open i done są wołane ze zdarzeń obiektów listy: nie usuwać jej w środku.
void choice_create(lv_obj_t *parent, const settings_t *s, void (*open)(param_t), void (*done)(void));
