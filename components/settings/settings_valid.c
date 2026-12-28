#include "settings.h"
#include "car.h"

#include <math.h>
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
         param_numeric(s->big[0]) && param_charted(s->chart[0]) && param_charted(s->chart[1]) && s->page <= 3 && s->bright >= BRIGHT_MIN && s->bright <= 100 && s->light <= 1 &&
         s->lang < LANG_COUNT;
}

_Static_assert(P_COUNT <= PARAMS_MAX, "za mało miejsca w ustawieniach");

bool settings_offered(const settings_t *s, int param) { return !(s->hidden[param / 8] >> (param % 8) & 1); }

void settings_offer(settings_t *s, int param, bool on)
{
  const uint8_t bit = (uint8_t)(1u << (param % 8));
  s->hidden[param / 8] = (uint8_t)(on ? s->hidden[param / 8] & ~bit : s->hidden[param / 8] | bit);
}

static float default_limit(int param, limit_t k)
{
  const param_def_t *d = &PARAMS[param];
  return k == LIMIT_COLD ? d->cold : k == LIMIT_WARN ? d->warn : d->crit;
}

static int steps(int param, float v) { return (int)lroundf(v / PARAMS[param].limit_step); }

float settings_limit(const settings_t *s, int param, limit_t k)
{
  const int16_t raw = s->limit[param][k];
  if (raw == LIMIT_NONE)
  {
    return NAN;
  }
  const param_def_t *d = &PARAMS[param];
  if (raw == LIMIT_DEFAULT || raw < steps(param, d->min) || raw > steps(param, d->max))
  {
    return default_limit(param, k);
  }
  return (float)raw * d->limit_step;
}

static void put_limit(settings_t *s, int param, limit_t k, float v)
{
  const float def = default_limit(param, k);
  const bool same = isnan(v) ? isnan(def) : !isnan(def) && steps(param, v) == steps(param, def);
  s->limit[param][k] = (int16_t)(same ? LIMIT_DEFAULT : isnan(v) ? LIMIT_NONE : steps(param, v));
}

void settings_limit_move(settings_t *s, int param, limit_t k, int dir)
{
  static const float START[LIMITS] = {0.2f, 0.8f, 0.9f};  // część zakresu, gdy nie ma wartości domyślnej
  const param_def_t *d = &PARAMS[param];
  int lo = steps(param, d->min), hi = steps(param, d->max);
  for (int j = 0; j < LIMITS; j++)
  {
    const float other = settings_limit(s, param, j);
    if (j < (int)k && !isnan(other))
    {
      lo = steps(param, other) + 1;
    }
    if (j > (int)k && !isnan(other))
    {
      hi = steps(param, other) - 1;
      break;
    }
  }
  if (lo > hi)
  {
    return;  // sąsiednie progi nie zostawiły miejsca
  }
  float v = settings_limit(s, param, k);
  int n;
  if (isnan(v))
  {
    v = default_limit(param, k);
    n = steps(param, isnan(v) ? d->min + START[k] * (d->max - d->min) : v);
  }
  else
  {
    n = steps(param, v) + dir;
  }
  n = n < lo ? lo : n > hi ? hi : n;
  put_limit(s, param, k, (float)n * d->limit_step);
}

void settings_limit_off(settings_t *s, int param, limit_t k) { put_limit(s, param, k, NAN); }

void settings_limits_reset(settings_t *s, int param)
{
  for (int k = 0; k < LIMITS; k++)
  {
    s->limit[param][k] = LIMIT_DEFAULT;
  }
}

void settings_apply(const settings_t *s)
{
  for (param_t p = 0; p < P_COUNT; p++)
  {
    if (param_numeric(p))
    {
      car_set_limits(p, (limits_t){settings_limit(s, p, LIMIT_COLD), settings_limit(s, p, LIMIT_WARN), settings_limit(s, p, LIMIT_CRIT)});
    }
  }
}

bool settings_unpack(const settings_blob_t *b, unsigned len, settings_t *out)
{
  static const uint8_t SIZE[SETTINGS_VERSION + 1] = {0, offsetof(settings_t, chart), offsetof(settings_t, hidden), sizeof(settings_t)};
  const unsigned size = b->version <= SETTINGS_VERSION ? SIZE[b->version] : 0;
  if (size == 0 || len != offsetof(settings_blob_t, s) + size)
  {
    return false;
  }
  settings_t s = SETTINGS_DEFAULT;  // czego nie było w starszej wersji, zostaje domyślne
  memcpy(&s, (const uint8_t *)b + offsetof(settings_blob_t, s), size);
  if (!settings_valid(&s))
  {
    return false;
  }
  *out = s;
  return true;
}
