#include "car.h"
#include "check.h"
#include "settings.h"

#include <math.h>
#include <string.h>

static bool with(void (*spoil)(settings_t *)) { settings_t s = SETTINGS_DEFAULT; spoil(&s); return settings_valid(&s); }
static void page(settings_t *s) { s->page = 4; }
static void chart(settings_t *s) { s->chart[1] = P_LEVER; }
static void chart_range(settings_t *s) { s->chart[0] = 0xFF; }
static void big(settings_t *s) { s->big[6] = P_COUNT; }
static void dial(settings_t *s) { s->dial[4] = P_COUNT; }
static void grid(settings_t *s) { s->grid[5] = 0xFF; }
static void strip_launch(settings_t *s) { s->big[0] = P_LAUNCH; }
static void strip_lever(settings_t *s) { s->big[0] = P_LEVER; }
static void black(settings_t *s) { s->bright = 0; }
static void dark(settings_t *s) { s->bright = 19; }
static void glare(settings_t *s) { s->bright = 101; }
static void theme(settings_t *s) { s->light = 2; }
static void lang(settings_t *s) { s->lang = LANG_COUNT; }
static void fine(settings_t *s) { s->page = 3; s->chart[1] = P_RPM; s->bright = 20; s->light = 1; s->lang = LANG_EN; s->big[0] = P_OUTSIDE; s->dial[0] = P_LAUNCH; }

static void defaults_are_valid(void) { CHECK(settings_valid(&SETTINGS_DEFAULT)); CHECK(with(fine)); }
static void nonsense_is_refused(void)
{
  void (*const bad[])(settings_t *) = {page, big, dial, grid, strip_launch, strip_lever, black, dark, glare, theme, lang, chart, chart_range};
  for (unsigned i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) CHECK(!with(bad[i]));
}

static void an_older_save_keeps_the_users_choice(void)
{
  settings_blob_t b = {.version = 1, .s = SETTINGS_DEFAULT};
  b.s.big[3] = P_INTAKE; b.s.lang = LANG_EN; b.s.bright = 55; b.s.chart[0] = b.s.chart[1] = b.s.hidden[0] = 0xFF;  // w wersji 1 nie było
  settings_t s = SETTINGS_DEFAULT, want = b.s;
  want.chart[0] = P_OIL; want.chart[1] = P_DSG; want.hidden[0] = 0;
  CHECK(settings_unpack(&b, 23, &s) && memcmp(&s, &want, sizeof(s)) == 0);
  b.version = 2;
  b.s.chart[0] = want.chart[0] = P_VOLT; b.s.chart[1] = want.chart[1] = P_RPM;
  CHECK(settings_unpack(&b, 25, &s) && memcmp(&s, &want, sizeof(s)) == 0);
}
static void a_save_comes_back(void)
{
  settings_blob_t b = {.version = SETTINGS_VERSION, .s = SETTINGS_DEFAULT};
  b.s.chart[1] = P_VOLT;
  settings_t s = SETTINGS_DEFAULT;
  CHECK(settings_unpack(&b, sizeof(b), &s) && s.chart[1] == P_VOLT);
  b.s.chart[0] = P_GEAR_REQ; b.s.chart[1] = P_GEAR;
  CHECK(settings_unpack(&b, sizeof(b), &s) && s.chart[0] == P_GEAR_REQ && s.chart[1] == P_GEAR);
}
static void a_strange_save_changes_nothing(void)
{
  settings_blob_t b = {.version = SETTINGS_VERSION, .s = SETTINGS_DEFAULT};
  settings_t s = SETTINGS_DEFAULT;
  b.s.bright = 50;
  CHECK(!settings_unpack(&b, sizeof(b) - 1, &s) && !settings_unpack(&b, 0, &s));
  b.version = 1;
  CHECK(!settings_unpack(&b, sizeof(b), &s));
  b.version = SETTINGS_VERSION + 1;
  CHECK(!settings_unpack(&b, sizeof(b), &s));
  b.version = SETTINGS_VERSION;
  b.s.bright = 5;
  CHECK(!settings_unpack(&b, sizeof(b), &s) && s.bright == 100);
}

static void parameters_switch_one_at_a_time(void)
{
  settings_t s = SETTINGS_DEFAULT;
  for (param_t p = 0; p < P_COUNT; p++) CHECK(settings_offered(&s, p));
  settings_offer(&s, P_LAUNCH, false);
  settings_offer(&s, P_OIL, false);
  for (param_t p = 0; p < P_COUNT; p++) CHECK(settings_offered(&s, p) == (p != P_LAUNCH && p != P_OIL));
  settings_offer(&s, P_OIL, true);
  CHECK(settings_offered(&s, P_OIL) && !settings_offered(&s, P_LAUNCH) && settings_valid(&s));
}

static float lim(const settings_t *s, param_t p, limit_t k) { return settings_limit(s, p, k); }
static void move(settings_t *s, param_t p, limit_t k, int dir, int times) { while (times--) settings_limit_move(s, p, k, dir); }
static void limits_start_at_the_defaults(void)
{
  const settings_t s = SETTINGS_DEFAULT;
  CHECK(lim(&s, P_OIL, LIMIT_COLD) == 70 && lim(&s, P_OIL, LIMIT_WARN) == 120 && lim(&s, P_OIL, LIMIT_CRIT) == 135);
  CHECK(isnan(lim(&s, P_SPEED, LIMIT_WARN)) && isnan(lim(&s, P_RPM, LIMIT_COLD)));
}
static void limits_move_by_a_step_and_back(void)
{
  settings_t s = SETTINGS_DEFAULT;
  move(&s, P_OIL, LIMIT_WARN, -1, 10);
  move(&s, P_RPM, LIMIT_WARN, 1, 3);
  move(&s, P_VOLT, LIMIT_COLD, -1, 5);
  CHECK(lim(&s, P_OIL, LIMIT_WARN) == 110 && lim(&s, P_RPM, LIMIT_WARN) == 6300 && fabsf(lim(&s, P_VOLT, LIMIT_COLD) - 11.5f) < 0.001f);
  move(&s, P_OIL, LIMIT_WARN, 1, 10);
  settings_limits_reset(&s, P_RPM);
  settings_limits_reset(&s, P_VOLT);
  CHECK(memcmp(&s, &SETTINGS_DEFAULT, sizeof(s)) == 0);  // powrót do domyślnej to znów „domyślna"
}
static void limits_keep_their_order_and_range(void)
{
  for (param_t p = 0; p < P_COUNT; p++)
    for (int k = 0; k < LIMITS && param_numeric(p); k++)
      for (int dir = -1; dir <= 1; dir += 2)
      {
        settings_t s = SETTINGS_DEFAULT;
        for (int j = 0; j < LIMITS; j++) move(&s, p, j, 1, 1);  // także te, których nie było
        move(&s, p, k, dir, 400);
        const float c = lim(&s, p, LIMIT_COLD), w = lim(&s, p, LIMIT_WARN), a = lim(&s, p, LIMIT_CRIT);
        CHECK(c < w && w < a && c >= PARAMS[p].min - 0.01f && a <= PARAMS[p].max + 0.01f);
      }
}
static void a_limit_can_be_switched_off(void)
{
  settings_t s = SETTINGS_DEFAULT;
  settings_limit_off(&s, P_OIL, LIMIT_CRIT);
  CHECK(isnan(lim(&s, P_OIL, LIMIT_CRIT)) && lim(&s, P_OIL, LIMIT_WARN) == 120);
  move(&s, P_OIL, LIMIT_WARN, 1, 20);  // bez alarmu wolno wyżej
  CHECK(lim(&s, P_OIL, LIMIT_WARN) == 140);
  move(&s, P_OIL, LIMIT_CRIT, 1, 1);
  CHECK(lim(&s, P_OIL, LIMIT_CRIT) == 141);
}
static void limits_survive_saving(void)
{
  settings_blob_t b = {.version = SETTINGS_VERSION, .s = SETTINGS_DEFAULT};
  settings_t s = SETTINGS_DEFAULT;
  move(&s, P_OIL, LIMIT_WARN, -1, 5);
  b.s = s;
  s = SETTINGS_DEFAULT;
  CHECK(settings_unpack(&b, sizeof(b), &s) && lim(&s, P_OIL, LIMIT_WARN) == 115);
  s.limit[P_OIL][LIMIT_WARN] = 9999;  // spoza zakresu: domyślny
  CHECK(lim(&s, P_OIL, LIMIT_WARN) == 120);
}
static void applied_limits_change_the_zone(void)
{
  settings_t s = SETTINGS_DEFAULT;
  car_t c = {0};
  shown_t v;
  car_set(&c, F_OIL, 116, 0);
  car_show(&c, P_OIL, LANG_PL, 0, &v);
  CHECK(v.zone == Z_NONE);
  move(&s, P_OIL, LIMIT_WARN, -1, 5);
  settings_apply(&s);
  car_show(&c, P_OIL, LANG_PL, 0, &v);
  CHECK(v.zone == Z_WARN);
  settings_apply(&SETTINGS_DEFAULT);
  car_show(&c, P_OIL, LANG_PL, 0, &v);
  CHECK(v.zone == Z_NONE);
}

int main(void)
{
  RUN(defaults_are_valid);
  RUN(nonsense_is_refused);
  RUN(an_older_save_keeps_the_users_choice);
  RUN(a_save_comes_back);
  RUN(parameters_switch_one_at_a_time);
  RUN(limits_start_at_the_defaults);
  RUN(limits_move_by_a_step_and_back);
  RUN(limits_keep_their_order_and_range);
  RUN(a_limit_can_be_switched_off);
  RUN(limits_survive_saving);
  RUN(applied_limits_change_the_zone);
  RUN(a_strange_save_changes_nothing);
  printf("%d failed\n", s_failed);
  return s_failed != 0;
}
