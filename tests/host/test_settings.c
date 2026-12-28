#include "car.h"
#include "check.h"
#include "settings.h"

static bool with(void (*spoil)(settings_t *)) { settings_t s = SETTINGS_DEFAULT; spoil(&s); return settings_valid(&s); }
static void page(settings_t *s) { s->page = 3; }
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
static void fine(settings_t *s) { s->page = 2; s->bright = 20; s->light = 1; s->lang = LANG_EN; s->big[0] = P_OUTSIDE; s->dial[0] = P_LAUNCH; }

static void defaults_are_valid(void) { CHECK(settings_valid(&SETTINGS_DEFAULT)); CHECK(with(fine)); }
static void nonsense_is_refused(void)
{
  void (*const bad[])(settings_t *) = {page, big, dial, grid, strip_launch, strip_lever, black, dark, glare, theme, lang};
  for (unsigned i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) CHECK(!with(bad[i]));
}

int main(void)
{
  RUN(defaults_are_valid);
  RUN(nonsense_is_refused);
  printf("%d failed\n", s_failed);
  return s_failed != 0;
}
