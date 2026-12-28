#include "log_logic.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

const mlg_field_t LOG_FIELDS[LOG_N] = {
    {"RPM", "rpm", 0},    {"Speed", "km/h", 0}, {"Coolant", "C", 0}, {"Oil", "C", 0},          {"DSG oil", "C", 0},      {"Voltage", "V", 2},
    {"Intake", "C", 0},   {"Load", "%", 1},     {"Outside", "C", 0}, {"Gear", "", 0},          {"Lever", "", 0},         {"Brake", "", 0},
    {"Launch", "", 0},    {"Engine link", "", 0}, {"Cluster link", "", 0}, {"DSG link", "", 0},
    {"Gear requested", "", 0}, {"Gear next", "", 0}, {"Air flow", "g/s", 1}, {"Injection", "ms", 2}, {"Trim 1", "%", 1}, {"Trim 2", "%", 1},
    {"DSG temp 2", "C", 0}, {"DSG temp 3", "C", 0}, {"Shaft 1", "rpm", 0}, {"Shaft 2", "rpm", 0}, {"Throttle", "%", 1}, {"Ignition", "deg", 1},
    {"Exhaust 1", "C", 0}, {"Exhaust 2", "C", 0}, {"Air pressure", "mbar", 0}, {"Tank", "l", 0},
    {"Fuel rate", "l/h", 1}, {"Fuel per 100 km", "l", 1}, {"0-100", "s", 1},
    {"Clutch slip", "rpm", 0},
};

log_act_t log_step(log_logic_t *l, bool card, bool write_ok, uint64_t free_kb)
{
  const bool was = l->rec;
  if (!card)
  {
    *l = (log_logic_t){.state = LOG_NO_CARD};
  }
  else if (was || !l->used)
  {
    l->used = true;
    l->state = was && !write_ok ? LOG_FAILED : free_kb < LOG_MIN_FREE_KB ? LOG_FULL : LOG_REC;
    l->rec = l->state == LOG_REC;
  }
  return l->rec == was ? LOG_KEEP : l->rec ? LOG_START : LOG_STOP;
}

int log_next_number(int next, const char *name)
{
  if (next < 0 || strlen(name) != 12 || strncasecmp(name, "r32_", 4) != 0 || (strcasecmp(name + 8, ".mlg") != 0 && strcasecmp(name + 8, ".csv") != 0))
  {
    return next;
  }
  int n = 0;
  for (int i = 4; i < 8; i++)
  {
    if (name[i] < '0' || name[i] > '9')
    {
      return next;
    }
    n = n * 10 + name[i] - '0';
  }
  return n >= 9999 ? -1 : n >= next ? n + 1 : next;
}

const char RAW_HEADER[] = "czas,modul,grupa,trojki f/a/b\n";

int log_raw_line(char out[RAW_LINE_MAX], const r32_raw_t *r, uint32_t t0)
{
  static const char *const NAME[R32_CHANNELS + 1] = {"silnik", "zegary", "DSG", "Haldex"};
  const uint32_t t = r->t - t0;
  int n = snprintf(out, RAW_LINE_MAX, "%lu.%03lu,%s,%d", (unsigned long)(t / 1000), (unsigned long)(t % 1000), NAME[r->ch], r->group);
  for (int i = 0; i + 2 < r->len; i += 3)
  {
    n += snprintf(out + n, (size_t)(RAW_LINE_MAX - n), "%c%02X/%d/%d", i == 0 ? ',' : ';', r->d[i], r->d[i + 1], r->d[i + 2]);
  }
  out[n++] = '\n';
  out[n] = '\0';
  return n;
}

void log_row(const car_t *c, const bool up[R32_CHANNELS], uint32_t now, float out[LOG_N])
{
  // Kolejność jak w LOG_FIELDS: 12 pól, LAUNCH, 3 stany połączeń, 16 pól, 3 wartości wyliczane, poślizg.
  static const uint8_t FIRST[12] = {F_RPM, F_SPEED, F_COOLANT, F_OIL, F_DSG, F_VOLT, F_INTAKE, F_LOAD, F_OUTSIDE, F_GEAR, F_LEVER, F_BRAKE};
  static const uint8_t MORE[16] = {F_GEAR_REQ, F_GEAR_NEXT, F_MAF, F_INJ, F_TRIM1, F_TRIM2, F_DSG2, F_DSG3,
                                   F_SHAFT1, F_SHAFT2, F_THROTTLE, F_IGN, F_EGT1, F_EGT2, F_BARO, F_TANK};
  static const uint8_t DERIVED[3] = {P_FUEL_H, P_FUEL_100, P_SPRINT};
  memset(out, 0, LOG_N * sizeof(out[0]));
  for (int i = 0; i < 12; i++)
  {
    car_get(c, FIRST[i], now, &out[i]);
  }
  for (int i = 0; i < 16; i++)
  {
    car_get(c, MORE[i], now, &out[16 + i]);
  }
  for (int i = 0; i < 3; i++)
  {
    const float v = car_value(c, DERIVED[i], now);
    out[32 + i] = isnan(v) ? 0 : v;
  }
  car_get(c, F_SLIP, now, &out[35]);
  out[12] = car_launch_ready(c, now);
  for (int i = 0; i < R32_CHANNELS; i++)
  {
    out[13 + i] = up[i];
  }
}
