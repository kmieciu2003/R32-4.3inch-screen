#include "sim.h"

#include <math.h>
#include <string.h>

static void sim_faults(scan_result_t *r, uint32_t now);

static const float KMH_PER_1000[7] = {0, 7.7f, 12.7f, 18.5f, 23.3f, 31.3f, 39.2f};  // przełożenia z r32.c

static float speed_at(uint32_t now) { return 87 + 60 * sinf((float)(now % 60000) / 1000.0f * 0.105f); }  // okres 60 s

static int gear_at(float speed)
{
  int gear = 6;
  while (gear > 1 && speed / KMH_PER_1000[gear] < 2.6f)
  {
    gear--;
  }
  return gear;
}

void sim_state(app_state_t *out, uint32_t now)
{
  const float t = (float)(now % 60000) / 1000.0f;
  const float speed = speed_at(now);
  int gear = 4, requested = 5;
  float rpm = 3250, oil = 103, dsg = 117;
  if (now != 0)
  {
    gear = gear_at(speed);
    requested = gear_at(speed_at(now + 1500));  // zadany wyprzedza załączony, jak w skrzyni
    rpm = speed / KMH_PER_1000[gear] * 1000;
    const float wave = (float)(now % SIM_PERIOD_MS) / SIM_PERIOD_MS * 6.2832f;  // okres 10 min, przez oba progi
    oil = roundf(95 + 28 * sinf(wave));
    dsg = roundf(83 + 36 * sinf(wave - 1.2f));
  }
  const float load = now == 0 ? 42 : 42 + 30 * sinf(t * 0.4f);
  const float ahead = rpm * KMH_PER_1000[gear] / KMH_PER_1000[requested];  // wałek z biegiem przygotowanym
  const float v[F_COUNT] = {
      [F_RPM] = rpm, [F_SPEED] = speed, [F_COOLANT] = 90, [F_VOLT] = 14.2f, [F_INTAKE] = 31,
      [F_LOAD] = load, [F_BRAKE] = 0, [F_OIL] = oil, [F_OUTSIDE] = 12, [F_DSG] = dsg,
      [F_LEVER] = LEVER_D, [F_GEAR] = (float)gear, [F_GEAR_REQ] = (float)requested,
      [F_MAF] = 0.000316f * rpm * load, [F_INJ] = 0.15f * load, [F_TRIM1] = 3 * sinf(t * 0.7f) - 1, [F_TRIM2] = 3 * sinf(t * 0.9f) + 1,
      [F_GEAR_NEXT] = (float)requested, [F_DSG2] = dsg + 2, [F_DSG3] = dsg + 5, [F_SHAFT1] = gear % 2 ? rpm : ahead,
      [F_SHAFT2] = gear % 2 ? ahead : rpm, [F_THROTTLE] = load, [F_IGN] = 18, [F_EGT1] = 640, [F_EGT2] = 650, [F_BARO] = 1005,
      [F_TANK] = 34,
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
  out->car.sprint.result = 6.5f;
  sim_faults(&out->scan, now);
}

// ---------------------------------------------------------------- błędy
#define STEP_MS 300

static struct { bool run, clearing, reading, read; int module; uint32_t from; } s_job;
static bool s_scanned, s_cleared[SCAN_MODULES], s_refused[SCAN_MODULES];

static void fill(scan_module_t *m, int i)
{
  static const struct { uint8_t addr, n; dtc_t code[3]; } FAULTS[] = {
      {0x01, 3, {{0x0491, 0x62, true}, {0x0492, 0x62, true}, {0x1114, 0x23, true}}},
      {0x03, 1, {{2214, 0x23, false}}},
      {0x20, 2, {{1495, 0x62, false}, {1499, 0x62, false}}},  // ukrywane
      {0x21, 2, {{1134, 0x62, false}, {1135, 0x23, false}}},
      {0x2C, 2, {{1274, 0x62, false}, {229, 0x23, false}}},
  };
  m->state = SCAN_ADDR[i] == 0x05 || SCAN_ADDR[i] == 0x14 ? SCAN_SILENT : SCAN_OK;
  m->clear_failed = s_refused[i];
  for (unsigned k = 0; k < sizeof(FAULTS) / sizeof(FAULTS[0]); k++)
  {
    if (FAULTS[k].addr == SCAN_ADDR[i] && !s_cleared[i])
    {
      m->n = FAULTS[k].n;
      memcpy(m->code, FAULTS[k].code, sizeof(FAULTS[k].code));
    }
  }
}

bool sim_scan(uint32_t now)
{
  if (s_job.run)
  {
    return false;
  }
  s_job.run = true;
  s_job.clearing = s_job.reading = false;
  s_job.from = now;
  s_scanned = true;
  memset(s_refused, 0, sizeof(s_refused));
  return true;
}

bool sim_clear(int module, uint32_t now)
{
  if (s_job.run)
  {
    return false;
  }
  s_job.run = s_job.clearing = true;
  s_job.reading = false;
  s_job.module = module;
  s_job.from = now;
  return true;
}

bool sim_haldex(uint32_t now)
{
  if (s_job.run)
  {
    return false;
  }
  s_job.run = s_job.reading = true;
  s_job.clearing = false;
  s_job.module = 6;
  s_job.from = now;
  return true;
}

static void sim_faults(scan_result_t *r, uint32_t now)
{
  int done = SCAN_MODULES;
  if (s_job.run && s_job.reading)
  {
    const int group = 1 + (int)((now - s_job.from) / 60);
    s_job.run = group <= 255;
    s_job.read = !s_job.run;
    r->busy = r->reading = s_job.run;
    r->current = s_job.module;
    r->data = SCAN_WAIT;
    r->group = group;
    r->groups = group / 18;
  }
  else if (s_job.run)
  {
    const int step = (int)((now - s_job.from) / STEP_MS);
    if (s_job.clearing && step >= 4)
    {
      s_job.run = false;
      s_refused[s_job.module] = SCAN_ADDR[s_job.module] == 0x21;
      s_cleared[s_job.module] = !s_refused[s_job.module];
    }
    else if (!s_job.clearing)
    {
      s_job.run = step < SCAN_MODULES;
      done = step;
    }
    r->busy = s_job.run;
    r->clearing = s_job.run && s_job.clearing;
    r->current = s_job.clearing ? s_job.module : step < SCAN_MODULES ? step : 0;
  }
  if (s_job.read && !r->reading)
  {
    r->data = SCAN_OK;
    r->groups = 14;
  }
  for (int i = 0; i < SCAN_MODULES && s_scanned; i++)
  {
    if (i < done && !(r->clearing && i == s_job.module))
    {
      fill(&r->m[i], i);
    }
    else
    {
      r->m[i].state = SCAN_WAIT;
    }
  }
}
