#pragma once
#include "app.h"
#include "lvgl.h"
#include "settings.h"

// Panel konfiguracyjny. Zmienia s i woła changed (ekran trzeba wtedy zbudować od nowa); closed: ZAMKNIJ.
// Oba są wołane ze zdarzeń obiektów panelu: nie usuwać ich w środku.
void panel_create(lv_obj_t *parent, settings_t *s, bool restored, void (*changed)(bool restored), void (*closed)(void), void (*choice)(void));
// Wiersze 0..4 i przyciski w nich, wspólne z param.c. cb może być NULL.
lv_obj_t *panel_row(lv_obj_t *parent, int i, const char *name);
lv_obj_t *panel_button(lv_obj_t *row, int x, int w, const char *text, bool on, lv_event_cb_t cb, int arg);
void panel_update(const app_state_t *a);
