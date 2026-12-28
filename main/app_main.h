#pragma once
#include "app.h"

// Wspólny stan programu, wewnętrzne dla main/. Ekran widzi tylko app.h.
uint32_t app_now(void);  // ms od startu
void app_start(void);    // źródło danych: auto (R32_SOURCE=car) albo symulacja

// Auto (can_task.c)
void can_task_start(void);
void app_put_value(r32_field_t f, float v);
void app_put_status(const bool up[R32_CHANNELS], const scan_result_t *scan);
void app_get_want(uint32_t *fields, bool *log_all);
bool app_take_scan(void);   // true raz po SKANUJ
int app_take_clear(void);   // moduł do skasowania albo -1
