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

const zoom_t ZOOM[ZOOMS] = {{600, 600, false}, {240, 240, false}, {120, 600, true}, {60, 300, true}, {30, 150, true}};

void history_push(ring_t *r, const car_t *c, uint32_t now)
{
  for (param_t p = 0; p < P_COUNT; p++)
  {
    r->v[p][r->pos] = param_charted(p) ? car_value(c, p, now) : NAN;
  }
  r->pos = (r->pos + 1) % HISTORY_LEN;
  r->n += r->n < HISTORY_LEN;
}

static bool tick(ring_t *r, uint32_t step, const car_t *c, uint32_t now)
{
  if (!r->started)
  {
    r->started = true;
    r->at = now - step;
  }
  bool added = false;
  while (now - r->at >= step)  // po zacięciu ekranu dochodzi kilka, żeby oś czasu się zgadzała
  {
    r->at += step;
    history_push(r, c, now);
    added = true;
  }
  return added;
}

int history_tick(history_t *h, const car_t *c, uint32_t now)
{
  return (tick(&h->slow, HISTORY_STEP_MS, c, now) ? HISTORY_SLOW : 0) | (tick(&h->fast, HISTORY_FAST_MS, c, now) ? HISTORY_FAST : 0);
}

float history_at(const history_t *h, param_t p, int zoom, int i)
{
  const ring_t *r = ZOOM[zoom].fast ? &h->fast : &h->slow;
  const int k = HISTORY_LEN - ZOOM[zoom].n + i;
  return k < HISTORY_LEN - r->n ? NAN : r->v[p][(r->pos + k) % HISTORY_LEN];
}
