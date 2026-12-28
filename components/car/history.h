#pragma once
#include "car.h"

// Dwie historie każdej wartości, którą da się narysować: ostatnie 10 minut co 1 s i ostatnie 2 minuty co 0,2 s.
// Zbierają się zawsze, więc wykres od razu jest pełny.
#define HISTORY_LEN 600
#define HISTORY_STEP_MS 1000
#define HISTORY_FAST_MS 200

typedef struct {
  float v[P_COUNT][HISTORY_LEN];  // NAN - brak danych
  int pos, n;
  uint32_t at;
  bool started;
} ring_t;
typedef struct { ring_t slow, fast; } history_t;  // wyzerowana jest pusta i gotowa do użycia

// Okresy wykresu, od najdłuższego.
#define ZOOMS 5
typedef struct { uint16_t seconds, n; bool fast; } zoom_t;  // n: ile najnowszych próbek
extern const zoom_t ZOOM[ZOOMS];

enum { HISTORY_SLOW = 1, HISTORY_FAST = 2 };  // bity: w której historii doszła próbka

uint32_t history_fields(void);  // pola auta, które trzeba czytać
void history_push(ring_t *r, const car_t *c, uint32_t now);
int history_tick(history_t *h, const car_t *c, uint32_t now);           // wołać często; oddaje bity HISTORY_*
float history_at(const history_t *h, param_t p, int zoom, int i);       // i: 0 najstarsza .. ZOOM[zoom].n-1 najnowsza; NAN - brak
