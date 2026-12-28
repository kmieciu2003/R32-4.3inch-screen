#pragma once
#include <stdbool.h>
#include <stdint.h>

// Ustawienia zapamiętywane między włączeniami. Wartości pól to param_t (car.h).
#define SLOTS_BIG 7   // listwa, środek, pod środkiem, 4 kafelki
#define SLOTS_DIAL 5  // łuk, 4 kafelki
#define SLOTS_GRID 6

typedef struct {
  uint8_t big[SLOTS_BIG], dial[SLOTS_DIAL], grid[SLOTS_GRID];
  uint8_t page;    // 0..2: Bieg, Zegar, Siatka
  uint8_t bright;  // 20..100 %
  uint8_t light;   // 1 - motyw jasny
  uint8_t lang;    // lang_t
} settings_t;

#define BRIGHT_MIN 20

extern const settings_t SETTINGS_DEFAULT;

bool settings_valid(const settings_t *s);
void settings_load(settings_t *out);        // z NVS; brak, zły albo nieznany zapis: SETTINGS_DEFAULT
void settings_save(const settings_t *s);    // zapis do flash, kilka ms
