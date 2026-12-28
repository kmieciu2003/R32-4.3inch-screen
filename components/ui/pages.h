#pragma once
#include "app.h"
#include "lvgl.h"
#include "settings.h"

// Strony 0..2: Bieg, Zegar, Siatka; istnieje jedna naraz. Strona 3, Wykres, jest w chart.h, a 4, Błędy, w faults.h.
#define PAGES 5
#define PAGE_CHART 3
#define PAGE_FAULTS 4

void pages_create(lv_obj_t *parent, int page, const settings_t *s, void (*on_tap)(int slot));
void pages_update(const app_state_t *a);
uint32_t pages_fields(void);  // pola auta potrzebne bieżącej stronie
uint8_t *page_params(settings_t *s, int page, int *n);
