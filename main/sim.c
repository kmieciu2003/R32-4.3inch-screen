#include "sim.h"

#include <math.h>
#include <string.h>

void sim_state(app_state_t *out, uint32_t now)
{
  static const float KMH_PER_1000[7] = {0, 7.7f, 12.7f, 18.5f, 23.3f, 31.3f, 39.2f};  // przełożenia z r32.c
  const float t = (float)(now % 60000) / 1000.0f;
  const float speed = 87 + 60 * sinf(t * 0.105f);  // okres 60 s
  int gear = 4;
  float rpm = 3250;
  if (now != 0)
  {
    for (gear = 6; gear > 1 && speed / KMH_PER_1000[gear] < 2.6f; gear--)
    {
    }
    rpm = speed / KMH_PER_1000[gear] * 1000;
  }
  const float v[F_COUNT] = {
      [F_RPM] = rpm, [F_SPEED] = speed, [F_COOLANT] = 90, [F_VOLT] = 14.2f, [F_INTAKE] = 31,
      [F_LOAD] = 42 + 30 * sinf(t * 0.4f), [F_BRAKE] = 0, [F_OIL] = 103, [F_OUTSIDE] = 12, [F_DSG] = 117,
      [F_LEVER] = LEVER_D, [F_GEAR] = (float)gear,
  };
  memset(out, 0, sizeof(*out));
  out->now = now;
  out->sim = true;
  for (int i = 0; i < R32_CHANNELS; i++)
  {
    out->up[i] = true;
  }
  for (int f = 0; f < F_COUNT; f++)
  {
    car_set(&out->car, f, v[f], now);
  }
}
