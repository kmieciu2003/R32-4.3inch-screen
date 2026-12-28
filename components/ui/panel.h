#pragma once
#include "app.h"
#include "lvgl.h"
#include "settings.h"

// Panel konfiguracyjny. Zmienia s i woła changed (ekran trzeba wtedy zbudować od nowa); closed: ZAMKNIJ.
// Oba są wołane ze zdarzeń obiektów panelu: nie usuwać ich w środku.
void panel_create(lv_obj_t *parent, settings_t *s, bool restored, void (*changed)(bool restored), void (*closed)(void));
void panel_update(const app_state_t *a);
