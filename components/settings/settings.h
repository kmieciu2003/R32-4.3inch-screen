#pragma once
#include <stdbool.h>
#include <stdint.h>

// Ustawienia zapamiętywane między włączeniami. Wartości pól to param_t (car.h).
#define SLOTS_BIG 7   // listwa, środek, pod środkiem, 4 kafelki
#define SLOTS_DIAL 5  // łuk, 4 kafelki
#define SLOTS_GRID 6
#define PARAMS_MAX 32  // miejsce na przyszłe parametry
#define HIDDEN_BYTES (PARAMS_MAX / 8)
typedef enum { LIMIT_COLD, LIMIT_WARN, LIMIT_CRIT, LIMITS } limit_t;  // min, max, alarm
#define LIMIT_DEFAULT INT16_MIN
#define LIMIT_NONE (INT16_MIN + 1)
#define SLOTS_CHART 2  // skala lewa, prawa; tylko liczbowe

typedef struct {
  uint8_t big[SLOTS_BIG], dial[SLOTS_DIAL], grid[SLOTS_GRID];
  uint8_t page;    // 0..3: Bieg, Zegar, Siatka, Wykres
  uint8_t bright;  // 20..100 %
  uint8_t light;   // 1 - motyw jasny
  uint8_t lang;    // lang_t
  uint8_t chart[SLOTS_CHART];    // od wersji 2; nowe pola dokładać na końcu (settings_unpack)
  uint8_t hidden[HIDDEN_BYTES];  // od wersji 3; bity param_t wyłączonych z listy wyboru, więc nowy parametr jest włączony
  int16_t limit[PARAMS_MAX][LIMITS];  // własne progi w krokach limit_step (car.h), LIMIT_DEFAULT albo LIMIT_NONE
} settings_t;

#define BRIGHT_MIN 20

extern const settings_t SETTINGS_DEFAULT;

bool settings_valid(const settings_t *s);
bool settings_offered(const settings_t *s, int param);  // czy jest na liście wyboru
void settings_offer(settings_t *s, int param, bool on);

// Progi. Zawsze min < max < alarm i wszystkie w zakresie wskaźnika.
float settings_limit(const settings_t *s, int param, limit_t k);          // NAN - bez progu
void settings_limit_move(settings_t *s, int param, limit_t k, int dir);   // o krok; z „brak" wraca do rozsądnej wartości
void settings_limit_off(settings_t *s, int param, limit_t k);
void settings_limits_reset(settings_t *s, int param);
void settings_apply(const settings_t *s);                                 // przekazuje progi do car.h

// Zapis w NVS: numer wersji i ustawienia. Zwiększyć przy zmianie settings_t albo kolejności param_t.
#define SETTINGS_VERSION 3
typedef struct __attribute__((packed)) { uint8_t version; settings_t s; } settings_blob_t;
bool settings_unpack(const settings_blob_t *b, unsigned len, settings_t *out);  // przyjmuje też starsze wersje; false: out bez zmian
void settings_load(settings_t *out);        // z NVS; brak, zły albo nieznany zapis: SETTINGS_DEFAULT
void settings_save(const settings_t *s);    // zapis do flash, kilka ms
