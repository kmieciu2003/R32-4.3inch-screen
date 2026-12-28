#pragma once
#include "car.h"
#include "lvgl.h"
#include "settings.h"

// Lista wszystkich parametrów otwierana z ustawień; dotknięty otwiera swoje ustawienia (param.h).
// open, done i on_page (pokaż tę stronę) są wołane ze zdarzeń obiektów listy: nie usuwać jej w środku.
void choice_create(lv_obj_t *parent, const settings_t *s, int page, void (*open)(param_t), void (*done)(void), void (*on_page)(int));
