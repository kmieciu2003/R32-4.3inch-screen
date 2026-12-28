#include "settings.h"
#include "car.h"

#include <stddef.h>
#include <string.h>

static bool params(const uint8_t *p, int n)
{
  for (int i = 0; i < n; i++)
  {
    if (p[i] >= P_COUNT)
    {
      return false;
    }
  }
  return true;
}

bool settings_valid(const settings_t *s)
{
  return params(s->big, SLOTS_BIG) && params(s->dial, SLOTS_DIAL) && params(s->grid, SLOTS_GRID) &&
         params(s->chart, SLOTS_CHART) &&
         param_numeric(s->big[0]) && param_numeric(s->chart[0]) && param_numeric(s->chart[1]) && s->page <= 3 && s->bright >= BRIGHT_MIN && s->bright <= 100 && s->light <= 1 &&
         s->lang < LANG_COUNT;
}

bool settings_unpack(const settings_blob_t *b, unsigned len, settings_t *out)
{
  const unsigned size = b->version == 1 ? offsetof(settings_t, chart) : b->version == SETTINGS_VERSION ? sizeof(settings_t) : 0;
  if (size == 0 || len != offsetof(settings_blob_t, s) + size)
  {
    return false;
  }
  settings_t s = SETTINGS_DEFAULT;  // czego nie było w starszej wersji, zostaje domyślne
  memcpy(&s, &b->s, size);
  if (!settings_valid(&s))
  {
    return false;
  }
  *out = s;
  return true;
}
