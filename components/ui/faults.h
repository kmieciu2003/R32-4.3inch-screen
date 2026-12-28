#pragma once
#include "app.h"
#include "lvgl.h"

// Strona Błędy: lista modułów (module < 0) albo kody jednego modułu. Samo otwarcie niczego nie wysyła do auta.
// open(-1): powrót do listy; wołane ze zdarzenia przycisku, więc nie usuwać w nim strony.
void faults_create(lv_obj_t *parent, int module, lang_t l, void (*open)(int module));
void faults_update(const app_state_t *a);
