#pragma once
#include "car.h"

// Ostatnie 10 minut każdej wartości liczbowej, próbka co 1 s. Zbiera się zawsze, więc wykres od razu jest pełny.
#define HISTORY_LEN 600
#define HISTORY_STEP_MS 1000

typedef struct {
  float v[P_COUNT][HISTORY_LEN];  // NAN - brak danych
  int pos, n;
  uint32_t at;
  bool started;
} history_t;  // wyzerowana jest pusta i gotowa do użycia

uint32_t history_fields(void);  // pola auta, które trzeba czytać
void history_push(history_t *h, const car_t *c, uint32_t now);
bool history_tick(history_t *h, const car_t *c, uint32_t now);  // wołać często; true: doszła próbka
float history_at(const history_t *h, param_t p, int i);         // i: 0 najstarsza .. HISTORY_LEN-1 najnowsza; NAN - brak
