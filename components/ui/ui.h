#pragma once
#include "history.h"
#include "settings.h"

// Cały ekran. Wszystko poniżej wołać z wątku LVGL. s musi istnieć dalej; changed: ustawienia do zapisania.
void ui_create(settings_t *s, void (*changed)(const settings_t *));
void ui_tick(void);  // co 50 ms: nowe wartości
int ui_page(void);
history_t *ui_history(void);  // do wypełnienia przed ui_create w symulacji
