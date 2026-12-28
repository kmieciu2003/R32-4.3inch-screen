#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "r32.h"
#include "text.h"

// Stan auta i to, jak go pokazać: 20 parametrów do wyboru, ich zakresy i progi, dźwignia z biegiem i LAUNCH.

typedef enum { P_RPM, P_SPEED, P_LEVER, P_OIL, P_DSG, P_COOLANT, P_VOLT, P_INTAKE, P_LOAD, P_OUTSIDE, P_LAUNCH, P_GEAR, P_GEAR_REQ,
  P_FUEL_H, P_FUEL_100, P_MAF, P_TRIM1, P_TRIM2, P_SPRINT, P_SLIP, P_COUNT } param_t;

// Z_NONE - w normie, Z_OK - LAUNCH gotowy
typedef enum { Z_NONE, Z_OK, Z_COLD, Z_WARN, Z_CRIT } zone_t;

typedef struct {
  text_id_t label, unit;
  float min, max;
  int dec;
  float step;              // zaokrąglenie na ekranie, 0 - bez
  float cold, warn, crit;  // progi domyślne, NAN - bez progu; obowiązujące: car_limits
  float chart_min, chart_max;  // skala wykresu: 5 linii siatki wypada na okrągłych liczbach
  float limit_step;        // o ile zmienia się próg w ustawieniach
} param_def_t;

// Pomiar 0-100 km/h z kolejnych odczytów prędkości; wynik zostaje do następnego udanego rozpędzania.
typedef struct {
  float result;             // s; 0 - jeszcze nie było
  float v;                  // poprzedni odczyt
  uint32_t t, stood, from;  // jego czas, ostatni odczyt na postoju, wyliczony start
  bool has, standing, first, run;
} sprint_t;

typedef struct { float v[F_COUNT]; uint32_t t[F_COUNT]; bool has[F_COUNT]; sprint_t sprint; } car_t;

typedef struct {
  char text[24];     // "—", gdy brak danych
  char lever, gear;  // tylko P_LEVER: 'D' i '4'; 0 - brak
  float frac;        // 0..1 na pasku, NAN - bez paska
  zone_t zone;
  bool valid;
} shown_t;

#define CAR_MAX_AGE_MS 5000

extern const param_def_t PARAMS[P_COUNT];

// Progi obowiązujące na ekranie: domyślne, dopóki car_set_limits ich nie zmieni. Tylko z wątku ekranu.
typedef struct { float cold, warn, crit; } limits_t;
limits_t car_limits(param_t p);
void car_set_limits(param_t p, limits_t l);

bool param_numeric(param_t p);  // ma zakres: pasek, progi, listwa u góry
bool param_charted(param_t p);  // ma skalę wykresu; także biegi, które zakresu nie mają
uint32_t param_fields(param_t p);  // bity 1u << r32_field_t potrzebne do pokazania parametru

void car_set(car_t *c, r32_field_t f, float v, uint32_t now);
bool car_get(const car_t *c, r32_field_t f, uint32_t now, float *v);  // false, gdy brak albo starsza niż CAR_MAX_AGE_MS
float car_value(const car_t *c, param_t p, uint32_t now);  // liczba, także wyliczana (spalanie, 0-100); NAN, gdy brak
bool car_launch_ready(const car_t *c, uint32_t now);
void car_show(const car_t *c, param_t p, lang_t l, uint32_t now, shown_t *out);
