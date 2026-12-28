#include "history.h"

#include <math.h>

uint32_t history_fields(void)
{
  uint32_t f = 0;
  for (param_t p = 0; p < P_COUNT; p++)
  {
    f |= param_charted(p) ? param_fields(p) : 0;
  }
  return f;
}

void history_push(history_t *h, const car_t *c, uint32_t now)
{
  for (param_t p = 0; p < P_COUNT; p++)
  {
    h->v[p][h->pos] = param_charted(p) ? car_value(c, p, now) : NAN;
  }
  h->pos = (h->pos + 1) % HISTORY_LEN;
  h->n += h->n < HISTORY_LEN;
}

bool history_tick(history_t *h, const car_t *c, uint32_t now)
{
  if (!h->started)
  {
    h->started = true;
    h->at = now - HISTORY_STEP_MS;
  }
  bool added = false;
  while (now - h->at >= HISTORY_STEP_MS)  // po zacięciu ekranu dochodzi kilka, żeby oś czasu się zgadzała
  {
    h->at += HISTORY_STEP_MS;
    history_push(h, c, now);
    added = true;
  }
  return added;
}

float history_at(const history_t *h, param_t p, int i)
{
  return i < HISTORY_LEN - h->n ? NAN : h->v[p][(h->pos + i) % HISTORY_LEN];
}
