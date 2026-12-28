#include "car.h"
#include "check.h"
#include "settings.h"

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
  b.s.big[3] = P_INTAKE; b.s.lang = LANG_EN; b.s.bright = 55; b.s.chart[0] = b.s.chart[1] = 0xFF;  // w wersji 1 nie było
  settings_t s = SETTINGS_DEFAULT, want = b.s;
  want.chart[0] = P_OIL; want.chart[1] = P_DSG;
  CHECK(settings_unpack(&b, 23, &s) && memcmp(&s, &want, sizeof(s)) == 0);
}
static void a_save_comes_back(void)
{
  settings_blob_t b = {.version = SETTINGS_VERSION, .s = SETTINGS_DEFAULT};
  b.s.chart[1] = P_VOLT;
  settings_t s = SETTINGS_DEFAULT;
  CHECK(settings_unpack(&b, sizeof(b), &s) && s.chart[1] == P_VOLT);
}
static void a_strange_save_changes_nothing(void)
{
  settings_blob_t b = {.version = SETTINGS_VERSION, .s = SETTINGS_DEFAULT};
  settings_t s = SETTINGS_DEFAULT;
  b.s.bright = 50;
  CHECK(!settings_unpack(&b, sizeof(b) - 1, &s) && !settings_unpack(&b, 0, &s));
  b.version = 1;
  CHECK(!settings_unpack(&b, sizeof(b), &s));
  b.version = 3;
  CHECK(!settings_unpack(&b, sizeof(b), &s));
  b.version = SETTINGS_VERSION;
  b.s.bright = 5;
  CHECK(!settings_unpack(&b, sizeof(b), &s) && s.bright == 100);
}

int main(void)
{
  RUN(defaults_are_valid);
  RUN(nonsense_is_refused);
  RUN(an_older_save_keeps_the_users_choice);
  RUN(a_save_comes_back);
  RUN(a_strange_save_changes_nothing);
  printf("%d failed\n", s_failed);
  return s_failed != 0;
}
