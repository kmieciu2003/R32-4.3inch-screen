#pragma once
#include "app.h"
#include "lvgl.h"
#include "settings.h"

// Lista parametrów na cały ekran, z bieżącymi wartościami. done(P_COUNT): zamknięto bez wyboru.
// page < 0: strona z bieżącym parametrem; on_page: trzeba zbudować listę od nowa z tą stroną.
// done i on_page są wołane ze zdarzenia obiektu listy: nie usuwać jej w środku.
void picker_create(lv_obj_t *parent, param_t current, bool (*fits)(param_t), const settings_t *s, int page, void (*done)(param_t), void (*on_page)(int));
void picker_update(const app_state_t *a);

// Gdy pól jest za mało, przedostatnie przełącza strony: "1/2 →". Testy zmniejszają siatkę.
#define PICKER_CELLS 12
extern int picker_cells;
int picker_pages(int items);
int picker_per_page(int items);

// Wspólna siatka 4 x 3, także dla choice.c; ostatnie pole zamyka listę, a przed nim jest przełącznik stron.
#define PICKER_CELL_H 134
lv_obj_t *picker_cell(lv_obj_t *parent, int i, bool on);
lv_obj_t *picker_name(lv_obj_t *cell, param_t p, lang_t l);
void picker_last(lv_obj_t *parent, const char *text, lv_event_cb_t cb, int items, int page, void (*on_page)(int));
