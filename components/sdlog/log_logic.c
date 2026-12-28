#include "log_logic.h"

#include <string.h>
#include <strings.h>

const mlg_field_t LOG_FIELDS[LOG_N] = {
    {"RPM", "rpm", 0},    {"Speed", "km/h", 0}, {"Coolant", "C", 0}, {"Oil", "C", 0},          {"DSG oil", "C", 0},      {"Voltage", "V", 2},
    {"Intake", "C", 0},   {"Load", "%", 1},     {"Outside", "C", 0}, {"Gear", "", 0},          {"Lever", "", 0},         {"Brake", "", 0},
    {"Launch", "", 0},    {"Engine link", "", 0}, {"Cluster link", "", 0}, {"DSG link", "", 0},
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
  if (next < 0 || strlen(name) != 12 || strncasecmp(name, "r32_", 4) != 0 || strcasecmp(name + 8, ".mlg") != 0)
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

void log_row(const car_t *c, const bool up[R32_CHANNELS], uint32_t now, float out[LOG_N])
{
  static const uint8_t FIELD[12] = {F_RPM, F_SPEED, F_COOLANT, F_OIL, F_DSG, F_VOLT, F_INTAKE, F_LOAD, F_OUTSIDE, F_GEAR, F_LEVER, F_BRAKE};
  for (int i = 0; i < 12; i++)
  {
    if (!car_get(c, FIELD[i], now, &out[i]))
    {
      out[i] = 0;
    }
  }
  out[12] = car_launch_ready(c, now);
  for (int i = 0; i < R32_CHANNELS; i++)
  {
    out[13 + i] = up[i];
  }
}
