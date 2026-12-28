#include "settings.h"
#include "car.h"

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
         param_numeric(s->big[0]) && s->page <= 2 && s->bright >= BRIGHT_MIN && s->bright <= 100 && s->light <= 1 &&
         s->lang < LANG_COUNT;
}
