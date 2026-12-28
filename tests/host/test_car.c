#include "car.h"
#include "check.h"
#include <math.h>
#include <string.h>

static car_t c;
static shown_t s;

static void put(r32_field_t f, float v) { car_set(&c, f, v, 1000); }
static const char *show(param_t p) { car_show(&c, p, LANG_PL, 1000, &s); return s.text; }
static bool is(param_t p, const char *t) { return strcmp(show(p), t) == 0; }
static zone_t zone(param_t p) { show(p); return s.zone; }
static void clear(void) { memset(&c, 0, sizeof(c)); }

static void values_are_formatted(void)
{
  clear();
  put(F_RPM, 3262); CHECK(is(P_RPM, "3250") && s.valid);
  put(F_VOLT, 14.23f); CHECK(is(P_VOLT, "14.2"));
  put(F_OUTSIDE, -0.3f); CHECK(is(P_OUTSIDE, "0"));
  put(F_OUTSIDE, -10); CHECK(is(P_OUTSIDE, "-10"));
  CHECK(is(P_OIL, "—") && !s.valid && isnan(s.frac) && s.zone == Z_NONE);
}

static void zones_follow_the_limits(void)
{
  clear();
  put(F_OIL, 69.9f); CHECK(zone(P_OIL) == Z_COLD);
  put(F_OIL, 70); CHECK(zone(P_OIL) == Z_NONE);
  put(F_OIL, 120); CHECK(zone(P_OIL) == Z_WARN);
  put(F_OIL, 135); CHECK(zone(P_OIL) == Z_CRIT);
  put(F_DSG, 115); CHECK(zone(P_DSG) == Z_WARN);
  put(F_COOLANT, 120); CHECK(zone(P_COOLANT) == Z_CRIT);
  put(F_VOLT, 11.9f); CHECK(zone(P_VOLT) == Z_COLD);
  put(F_VOLT, 15.5f); CHECK(zone(P_VOLT) == Z_CRIT);
  put(F_INTAKE, -20); CHECK(zone(P_INTAKE) == Z_NONE);
  put(F_RPM, 6500); CHECK(zone(P_RPM) == Z_CRIT);
  put(F_SPEED, 250); CHECK(zone(P_SPEED) == Z_NONE);
}

static void the_bar_stays_in_its_range(void)
{
  clear();
  put(F_RPM, 7400); show(P_RPM); CHECK(s.frac == 1);
  put(F_RPM, 3500); show(P_RPM); CHECK(fabsf(s.frac - 0.5f) < 0.001f);
  put(F_OIL, 10); show(P_OIL); CHECK(s.frac == 0);
}

static bool lever(float l, float g, const char *t, char a, char b)
{
  clear();
  put(F_LEVER, l); put(F_GEAR, g);
  return is(P_LEVER, t) && s.lever == a && s.gear == b && s.valid;
}

static void the_lever_shows_the_gear(void)
{
  CHECK(lever(LEVER_D, 4, "D4", 'D', '4'));
  CHECK(lever(LEVER_S, 2, "S2", 'S', '2'));
  CHECK(lever(LEVER_M, 3, "M3", 'M', '3'));
  CHECK(lever(LEVER_P, 0, "P", 'P', 0));
  CHECK(lever(LEVER_N, 3, "N", 'N', 0));
  CHECK(lever(LEVER_R, -1, "R", 'R', 0));
  CHECK(lever(LEVER_D, 0, "D", 'D', 0));
  clear();
  put(F_GEAR, 3); CHECK(is(P_LEVER, "—") && s.lever == 0);
}

static void an_old_value_disappears(void)
{
  float v;
  clear();
  car_set(&c, F_OIL, 90, 0);
  CHECK(car_get(&c, F_OIL, 5000, &v) && v == 90 && !car_get(&c, F_OIL, 5001, &v));
  car_set(&c, F_OIL, 91, 0xFFFFFF00u);
  CHECK(car_get(&c, F_OIL, 0x100, &v) && !car_get(&c, F_OIL, 6000, &v));
  CHECK(!car_get(&c, F_DSG, 0, &v));
}

static void launch_tells_the_first_thing_missing(void)
{
  clear();
  CHECK(is(P_LAUNCH, "DŹWIGNIA ?") && s.zone == Z_WARN);
  put(F_LEVER, LEVER_D); CHECK(is(P_LAUNCH, "S / M"));
  put(F_LEVER, LEVER_S); CHECK(is(P_LAUNCH, "PRĘDKOŚĆ ?"));
  put(F_SPEED, 1); CHECK(is(P_LAUNCH, "JEDZIE"));
  put(F_SPEED, 0.5f); CHECK(is(P_LAUNCH, "HAMULEC ?"));
  put(F_BRAKE, 0); CHECK(is(P_LAUNCH, "HAMULEC"));
  put(F_BRAKE, 1); CHECK(is(P_LAUNCH, "PŁYN ?"));
  put(F_COOLANT, 70); CHECK(is(P_LAUNCH, "PŁYN ↓"));
  put(F_COOLANT, 122); CHECK(is(P_LAUNCH, "PŁYN ↑"));
  put(F_COOLANT, 71); CHECK(is(P_LAUNCH, "OLEJ ?"));
  put(F_OIL, 70.9f); CHECK(is(P_LAUNCH, "OLEJ ↓"));
  put(F_OIL, 121); CHECK(is(P_LAUNCH, "DSG ?"));
  put(F_DSG, 49); CHECK(is(P_LAUNCH, "DSG ↓"));
  put(F_DSG, 101); CHECK(is(P_LAUNCH, "DSG ↑"));
  put(F_DSG, 100); CHECK(is(P_LAUNCH, "GOTOWY") && s.zone == Z_OK && s.valid && isnan(s.frac));
  put(F_LEVER, LEVER_M); CHECK(is(P_LAUNCH, "GOTOWY"));
  car_show(&c, P_LAUNCH, LANG_EN, 1000, &s); CHECK(strcmp(s.text, "READY") == 0);
}

static void both_gears_are_shown_apart(void)
{
  memset(&c, 0, sizeof(c));
  CHECK(is(P_GEAR, "—") && is(P_GEAR_REQ, "—"));
  put(F_LEVER, LEVER_D); put(F_GEAR, 3); put(F_GEAR_REQ, 4);
  CHECK(is(P_GEAR, "3") && s.valid && s.zone == Z_NONE && isnan(s.frac) && is(P_GEAR_REQ, "4") && is(P_LEVER, "D3"));
  put(F_GEAR, -1); put(F_GEAR_REQ, -1);
  CHECK(is(P_GEAR, "R") && is(P_GEAR_REQ, "R"));
  put(F_GEAR, 0); put(F_GEAR_REQ, 0); put(F_LEVER, LEVER_N);
  CHECK(is(P_GEAR, "N") && is(P_GEAR_REQ, "N"));
  put(F_LEVER, LEVER_P);
  CHECK(is(P_GEAR, "P") && is(P_GEAR_REQ, "P"));
}

static void fuel_comes_from_the_air(void)
{
  clear();
  CHECK(is(P_FUEL_H, "—") && is(P_FUEL_100, "—") && is(P_MAF, "—"));
  put(F_MAF, 3.08f); put(F_INJ, 2.5f); put(F_SPEED, 0);
  CHECK(is(P_MAF, "3.1") && is(P_FUEL_H, "1.0") && is(P_FUEL_100, "—") && !s.valid);  // na postoju nie ma l/100
  put(F_MAF, 30); put(F_SPEED, 100);
  CHECK(is(P_FUEL_H, "9.9") && is(P_FUEL_100, "9.9"));
  put(F_INJ, 0);  // hamowanie silnikiem: wtrysk odcięty
  CHECK(is(P_FUEL_H, "0.0") && is(P_FUEL_100, "0.0") && is(P_MAF, "30.0"));
  put(F_INJ, 10); put(F_MAF, 200); put(F_SPEED, 6);
  CHECK(is(P_FUEL_100, "99.9"));
  put(F_TRIM1, -1.56f); put(F_TRIM2, 9.4f);
  CHECK(is(P_TRIM1, "-1.6") && is(P_TRIM2, "9.4") && s.zone == Z_NONE);
  put(F_TRIM1, -0.01f); CHECK(is(P_TRIM1, "0.0"));
}

// Prędkość co step ms: ruch w chwili go, przyspieszenie a km/h na sekundę.
static void drive(uint32_t from, uint32_t to, uint32_t step, uint32_t go, float a)
{
  for (uint32_t t = from; t < to; t += step) car_set(&c, F_SPEED, t <= go ? 0 : (float)(t - go) / 1000 * a, t);
}
static float sprint(void) { return car_value(&c, P_SPRINT, 0); }
static void a_sprint_is_timed_from_standstill_to_100(void)
{
  clear();
  CHECK(is(P_SPRINT, "—"));
  drive(0, 9000, 300, 1100, 100 / 6.5f);
  CHECK(fabsf(sprint() - 6.5f) < 0.05f && is(P_SPRINT, "6.5") && s.valid);
  for (uint32_t t = 9000; t < 60000; t += 300) car_set(&c, F_SPEED, 0, t);
  CHECK(fabsf(sprint() - 6.5f) < 0.05f);  // wynik zostaje
  drive(60000, 70000, 300, 61000, 100 / 8.0f);
  CHECK(fabsf(sprint() - 8) < 0.05f);
  clear();
  drive(0xFFFFF000u, 0xFFFFFFF0u, 300, 0xFFFFFFF0u, 0);
  for (uint32_t k = 0; k < 40; k++) car_set(&c, F_SPEED, (float)k * 5, k * 300);  // przez przewinięcie zegara
  CHECK(fabsf(sprint() - 6) < 0.3f);
}
static void other_drives_give_no_sprint(void)
{
  clear();
  for (uint32_t k = 0; k < 40; k++) car_set(&c, F_SPEED, 40 + (float)k * 3, k * 300);  // bez postoju
  CHECK(isnan(sprint()));
  clear();
  drive(0, 60000, 300, 1100, 2);  // 50 s do setki: zwykła jazda
  CHECK(isnan(sprint()));
  clear();
  drive(0, 4000, 300, 1100, 15);
  drive(6000, 12000, 300, 1100, 15);  // 2 s bez odczytów
  CHECK(isnan(sprint()));
}

static void slip_is_rounded_to_tens(void)
{
  clear();
  CHECK(is(P_SLIP, "—"));
  put(F_SLIP, 32); CHECK(is(P_SLIP, "30") && s.zone == Z_NONE);
  put(F_SLIP, -4); CHECK(is(P_SLIP, "0"));
  put(F_SLIP, -128); CHECK(is(P_SLIP, "-130"));
}

static void a_param_asks_for_its_fields(void)
{
  CHECK(param_fields(P_OIL) == 1u << F_OIL);
  CHECK(param_fields(P_LEVER) == (1u << F_LEVER | 1u << F_GEAR));
  CHECK(param_fields(P_LAUNCH) == (1u << F_LEVER | 1u << F_SPEED | 1u << F_BRAKE | 1u << F_COOLANT | 1u << F_OIL | 1u << F_DSG));
  int n = 0;
  for (int p = 0; p < P_COUNT; p++) n += param_numeric(p);
  CHECK(param_fields(P_FUEL_H) == (1u << F_MAF | 1u << F_INJ) && param_fields(P_FUEL_100) == (1u << F_MAF | 1u << F_INJ | 1u << F_SPEED));
  CHECK(param_fields(P_SPRINT) == 1u << F_SPEED && param_fields(P_TRIM2) == 1u << F_TRIM2);
  CHECK(param_charted(P_GEAR) && param_charted(P_GEAR_REQ) && param_charted(P_OIL) && !param_charted(P_LEVER) && !param_charted(P_LAUNCH) && !param_charted(P_SPRINT));
  CHECK(param_fields(P_SLIP) == (1u << F_SLIP | 1u << F_GEAR) && param_charted(P_SLIP));
  CHECK(n == 15 && !param_numeric(P_SPRINT) && !param_numeric(P_LEVER) && !param_numeric(P_LAUNCH) && !param_numeric(P_GEAR) && !param_numeric(P_GEAR_REQ));
  CHECK(param_fields(P_GEAR) == (1u << F_GEAR | 1u << F_LEVER) && param_fields(P_GEAR_REQ) == (1u << F_GEAR_REQ | 1u << F_LEVER));
}

int main(void)
{
  RUN(values_are_formatted);
  RUN(zones_follow_the_limits);
  RUN(the_bar_stays_in_its_range);
  RUN(the_lever_shows_the_gear);
  RUN(an_old_value_disappears);
  RUN(launch_tells_the_first_thing_missing);
  RUN(both_gears_are_shown_apart);
  RUN(fuel_comes_from_the_air);
  RUN(a_sprint_is_timed_from_standstill_to_100);
  RUN(other_drives_give_no_sprint);
  RUN(slip_is_rounded_to_tens);
  RUN(a_param_asks_for_its_fields);
  printf("%d failed\n", s_failed);
  return s_failed != 0;
}
