#pragma once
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

extern const settings_t SETTINGS_DEFAULT;
