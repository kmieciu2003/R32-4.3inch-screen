#pragma once
#include <stdbool.h>
#include <stdint.h>

// Ustawienia zapamiętywane między włączeniami. Wartości pól to param_t (car.h).
#define SLOTS_BIG 7   // listwa, środek, pod środkiem, 4 kafelki
#define SLOTS_DIAL 5  // łuk, 4 kafelki
#define SLOTS_GRID 6
#define SLOTS_CHART 2  // skala lewa, prawa; tylko liczbowe

typedef struct {
  uint8_t big[SLOTS_BIG], dial[SLOTS_DIAL], grid[SLOTS_GRID];
  uint8_t page;    // 0..3: Bieg, Zegar, Siatka, Wykres
  uint8_t bright;  // 20..100 %
  uint8_t light;   // 1 - motyw jasny
  uint8_t lang;    // lang_t
  uint8_t chart[SLOTS_CHART];  // od wersji 2; nowe pola dokładać na końcu (settings_unpack)
} settings_t;

#define BRIGHT_MIN 20

extern const settings_t SETTINGS_DEFAULT;

bool settings_valid(const settings_t *s);

// Zapis w NVS: numer wersji i ustawienia. Zwiększyć przy zmianie settings_t albo kolejności param_t.
#define SETTINGS_VERSION 2
typedef struct { uint8_t version; settings_t s; } settings_blob_t;
bool settings_unpack(const settings_blob_t *b, unsigned len, settings_t *out);  // przyjmuje też wersję 1; false: out bez zmian
void settings_load(settings_t *out);        // z NVS; brak, zły albo nieznany zapis: SETTINGS_DEFAULT
void settings_save(const settings_t *s);    // zapis do flash, kilka ms
