#pragma once
#include "car.h"
#include "mlg.h"

// Decyzje i treść logu, bez karty i RTOS. Włożona karta = log rusza; jeden plik na włożenie karty.
typedef enum { LOG_NO_CARD, LOG_REC, LOG_FULL, LOG_FAILED } log_state_t;
typedef enum { LOG_KEEP, LOG_START, LOG_STOP } log_act_t;
typedef struct { bool rec, used; log_state_t state; } log_logic_t;  // used: ta karta miała już swój log

#define LOG_MIN_FREE_KB 4096
#define LOG_N 16

extern const mlg_field_t LOG_FIELDS[LOG_N];

// write_ok: ostatni zapis się udał. Po błędzie albo pełnej karcie log wraca dopiero z następną kartą.
log_act_t log_step(log_logic_t *l, bool card, bool write_ok, uint64_t free_kb);

// Numer następnego pliku: zacząć od 1 i podać po kolei każdą nazwę z katalogu. -1: numery się skończyły.
int log_next_number(int next, const char *name);

// MLG nie zna braku danych: zapisywane jest 0, a pola „... link" mówią, czy to pomiar.
void log_row(const car_t *c, const bool up[R32_CHANNELS], uint32_t now, float out[LOG_N]);
