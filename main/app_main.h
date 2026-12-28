#pragma once
#include "app.h"

// Wspólny stan programu, wewnętrzne dla main/. Ekran widzi tylko app.h.
uint32_t app_now(void);  // ms od startu
void app_start(void);    // źródło danych: auto (R32_SOURCE=car) albo symulacja

// Auto (can_task.c)
void can_task_start(void);
void app_put_value(r32_field_t f, float v);
void app_put_status(const bool up[R32_CHANNELS], const scan_result_t *scan);
void app_put_raw(const r32_raw_t *raw);  // odrzuca, gdy nie ma logu albo karta nie nadąża
void app_get_want(uint32_t *fields, bool *log_all);
bool app_take_scan(void);   // true raz po SKANUJ
bool app_take_haldex(void); // true raz po ODCZYTAJ DANE
int app_take_clear(void);   // moduł do skasowania albo -1

// Karta (log_task.c)
void log_task_start(void);
bool app_take_raw(r32_raw_t *raw);  // false: kolejka pusta (w symulacji zawsze)
unsigned app_raw_lost(void);
void app_put_log(log_state_t state, const char *file);  // podczas zapisu czytane są wszystkie grupy
