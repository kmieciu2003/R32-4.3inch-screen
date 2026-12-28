#include "car.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

// Zakresy i progi z PiCAN (ui/qml/Channels.qml).
const param_def_t PARAMS[P_COUNT] = {
    [P_RPM] = {T_RPM, T_U_RPM, 0, 7000, 0, 50, NAN, 6000, 6500, 0, 8000, 100},
    [P_SPEED] = {T_SPEED, T_U_KMH, 0, 260, 0, 0, NAN, NAN, NAN, 0, 240, 5},
    [P_LEVER] = {T_LEVER, T_EMPTY, 0, 0, 0, 0, NAN, NAN, NAN, 0, 0, 0},
    [P_OIL] = {T_OIL, T_U_C, 40, 150, 0, 0, 70, 120, 135, 30, 150, 1},
    [P_DSG] = {T_DSG, T_U_C, 40, 150, 0, 0, 50, 115, 130, 30, 150, 1},
    [P_COOLANT] = {T_COOLANT, T_U_C, 40, 130, 0, 0, 70, 110, 120, 30, 130, 1},
    [P_VOLT] = {T_VOLT, T_U_V, 10, 16, 1, 0, 12.0f, 15.0f, 15.5f, 10, 16, 0.1f},
    [P_INTAKE] = {T_INTAKE, T_U_C, -20, 80, 0, 0, NAN, 60, 70, -20, 80, 1},
    [P_LOAD] = {T_LOAD, T_U_PCT, 0, 100, 0, 0, NAN, NAN, NAN, 0, 100, 5},
    [P_OUTSIDE] = {T_OUTSIDE, T_U_C, -30, 50, 0, 0, 3, NAN, NAN, -30, 50, 1},
    [P_LAUNCH] = {T_LAUNCH, T_EMPTY, 0, 0, 0, 0, NAN, NAN, NAN, 0, 0, 0},
    [P_GEAR] = {T_GEAR, T_EMPTY, 0, 0, 0, 0, NAN, NAN, NAN, -2, 6, 0},
    [P_GEAR_REQ] = {T_GEAR_REQ, T_EMPTY, 0, 0, 0, 0, NAN, NAN, NAN, -2, 6, 0},
    [P_FUEL_H] = {T_FUEL_H, T_U_LH, 0, 80, 1, 0, NAN, NAN, NAN, 0, 80, 1},
    [P_FUEL_100] = {T_FUEL_100, T_U_L100, 0, 40, 1, 0, NAN, NAN, NAN, 0, 40, 0.5f},
    [P_MAF] = {T_MAF, T_U_GS, 0, 240, 1, 0, NAN, NAN, NAN, 0, 240, 5},
    [P_TRIM1] = {T_TRIM1, T_U_PCT, -25, 25, 1, 0, NAN, NAN, NAN, -20, 20, 0.5f},
    [P_TRIM2] = {T_TRIM2, T_U_PCT, -25, 25, 1, 0, NAN, NAN, NAN, -20, 20, 0.5f},
    [P_SPRINT] = {T_SPRINT, T_U_S, 0, 0, 1, 0, NAN, NAN, NAN, 0, 0, 0},
    [P_SLIP] = {T_SLIP, T_U_RPM, -500, 1500, 0, 10, NAN, NAN, NAN, -500, 1500, 50},
};

static limits_t s_limits[P_COUNT];
static bool s_changed[P_COUNT];

limits_t car_limits(param_t p)
{
  return s_changed[p] ? s_limits[p] : (limits_t){PARAMS[p].cold, PARAMS[p].warn, PARAMS[p].crit};
}

void car_set_limits(param_t p, limits_t l)
{
  s_limits[p] = l;
  s_changed[p] = true;
}

bool param_charted(param_t p) { return PARAMS[p].chart_max > PARAMS[p].chart_min; }
bool param_numeric(param_t p) { return PARAMS[p].max > PARAMS[p].min; }

static r32_field_t field_of(param_t p)
{
  static const uint8_t F[P_COUNT] = {F_RPM, F_SPEED, F_LEVER, F_OIL, F_DSG, F_COOLANT, F_VOLT, F_INTAKE, F_LOAD, F_OUTSIDE, F_LEVER, F_GEAR, F_GEAR_REQ, F_MAF, F_MAF, F_MAF, F_TRIM1, F_TRIM2, F_SPEED, F_SLIP};
  return F[p];
}

uint32_t param_fields(param_t p)
{
#define BIT(f) (1u << (f))
  if (p == P_LAUNCH)
  {
    return BIT(F_LEVER) | BIT(F_SPEED) | BIT(F_BRAKE) | BIT(F_COOLANT) | BIT(F_OIL) | BIT(F_DSG);
  }
  if (p == P_FUEL_H || p == P_FUEL_100)
  {
    return BIT(F_MAF) | BIT(F_INJ) | (p == P_FUEL_100 ? BIT(F_SPEED) : 0);
  }
  return BIT(field_of(p)) | (p == P_LEVER ? BIT(F_GEAR) : p == P_GEAR || p == P_GEAR_REQ ? BIT(F_LEVER) : p == P_SLIP ? BIT(F_GEAR) : 0);
}

#define SPRINT_GAP_MS 1500   // po dłuższej przerwie w odczytach pomiar nie ma sensu
#define SPRINT_MAX_MS 30000  // wolniej to zwykła jazda

// Odczyty są co 0,2-0,5 s, więc start i 100 km/h są wyliczane prostą między sąsiednimi odczytami.
static void sprint_step(sprint_t *s, float v, uint32_t now)
{
  const uint32_t dt = now - s->t;
  const float dv = v - s->v;
  const bool gap = !s->has || dt > SPRINT_GAP_MS;
  if (v < 1)
  {
    s->standing = true;
    s->run = false;
    s->stood = now;
  }
  else if (gap)
  {
    s->standing = s->run = false;
  }
  else if (s->standing)
  {
    s->standing = false;
    s->run = s->first = true;
  }
  else if (s->run)
  {
    if (s->first)
    {
      const float most = (float)(s->t - s->stood), back = dv > 0 ? s->v * (float)dt / dv : most;
      s->from = s->t - (uint32_t)fminf(back, most);
      s->first = false;
    }
    if (v >= 100)
    {
      s->result = ((float)(s->t - s->from) + (100 - s->v) * (float)dt / dv) / 1000;
    }
    s->run = v < 100 && now - s->from <= SPRINT_MAX_MS;
  }
  s->v = v;
  s->t = now;
  s->has = true;
}

void car_set(car_t *c, r32_field_t f, float v, uint32_t now)
{
  if (f == F_SPEED)
  {
    sprint_step(&c->sprint, v, now);
  }
  c->v[f] = v;
  c->t[f] = now;
  c->has[f] = true;
}

bool car_get(const car_t *c, r32_field_t f, uint32_t now, float *v)
{
  if (!c->has[f] || now - c->t[f] > CAR_MAX_AGE_MS)
  {
    return false;
  }
  *v = c->v[f];
  return true;
}

float car_value(const car_t *c, param_t p, uint32_t now)
{
  float v, inj, speed;
  if (p == P_SPRINT)
  {
    return c->sprint.result > 0 ? c->sprint.result : NAN;
  }
  if (!car_get(c, field_of(p), now, &v))
  {
    return NAN;
  }
  if (p != P_FUEL_H && p != P_FUEL_100)
  {
    return v;
  }
  // Benzyna z masy powietrza: 14,7 kg powietrza na kg, 745 g/l. Wtrysk 0 ms = odcięty (hamowanie silnikiem).
  const float per_h = car_get(c, F_INJ, now, &inj) && inj <= 0 ? 0 : v * 3600 / (14.7f * 745);
  if (p == P_FUEL_H)
  {
    return per_h;
  }
  return car_get(c, F_SPEED, now, &speed) && speed >= 5 ? fminf(per_h / speed * 100, 99.9f) : NAN;
}

// Pierwszy niespełniony warunek startu: tekst i dopisek ("", " ?", " ↓", " ↑"). true - gotowe.
// Progi szacunkowe (jak w PiCAN): fabrycznych dla R32/02E nie znaleziono. ESP i kąta kierownicy nie sprawdzamy.
static bool launch(const car_t *c, uint32_t now, text_id_t *why, const char **mark)
{
  float v;
  *mark = " ?";
  *why = T_L_LEVER;
  if (!car_get(c, F_LEVER, now, &v)) return false;
  *mark = "";
  *why = T_L_SM;
  if (v != LEVER_S && v != LEVER_M) return false;
  *mark = " ?";
  *why = T_SPEED;
  if (!car_get(c, F_SPEED, now, &v)) return false;
  *mark = "";
  *why = T_L_MOVING;
  if (v > 0.5f) return false;
  *mark = " ?";
  *why = T_L_BRAKE;
  if (!car_get(c, F_BRAKE, now, &v)) return false;
  *mark = "";
  if (((int)v & 3) == 0) return false;
  static const struct { r32_field_t f; text_id_t name; float lo, hi; } TEMPS[] = {
      {F_COOLANT, T_COOLANT, 71, 121}, {F_OIL, T_OIL, 71, 121}, {F_DSG, T_DSG, 50, 100}};
  for (int i = 0; i < 3; i++)
  {
    const bool got = car_get(c, TEMPS[i].f, now, &v);
    if (!got || v < TEMPS[i].lo || v > TEMPS[i].hi)
    {
      *why = TEMPS[i].name;
      *mark = !got ? " ?" : v < TEMPS[i].lo ? " ↓" : " ↑";
      return false;
    }
  }
  *why = T_L_READY;
  return true;
}

bool car_launch_ready(const car_t *c, uint32_t now)
{
  text_id_t why;
  const char *mark;
  return launch(c, now, &why, &mark);
}

static void show_lever(const car_t *c, uint32_t now, float code, shown_t *out)
{
  float g;
  out->lever = "PRNDSM"[(int)code];
  if (code >= LEVER_D && car_get(c, F_GEAR, now, &g) && g >= 1 && g <= 6)
  {
    out->gear = (char)('0' + (int)g);
  }
  snprintf(out->text, sizeof(out->text), out->gear ? "%c%c" : "%c", out->lever, out->gear);
}

void car_show(const car_t *c, param_t p, lang_t l, uint32_t now, shown_t *out)
{
  memset(out, 0, sizeof(*out));
  out->frac = NAN;
  if (p == P_LAUNCH)
  {
    text_id_t why;
    const char *mark;
    const bool ready = launch(c, now, &why, &mark);
    snprintf(out->text, sizeof(out->text), "%s%s", tr(l, why), mark);
    out->zone = ready ? Z_OK : Z_WARN;
    out->valid = true;
    return;
  }
  const float v = car_value(c, p, now);
  if (isnan(v))
  {
    strcpy(out->text, "—");
    return;
  }
  out->valid = true;
  if (p == P_LEVER)
  {
    show_lever(c, now, v, out);
    return;
  }
  if (p == P_GEAR || p == P_GEAR_REQ)
  {
    float lever;
    const bool park = car_get(c, F_LEVER, now, &lever) && lever == LEVER_P;
    out->text[0] = v >= 1 && v <= 6 ? (char)('0' + (int)v) : v < 0 ? 'R' : park ? 'P' : 'N';
    return;
  }
  const param_def_t *d = &PARAMS[p];
  if (p == P_SPRINT)
  {
    snprintf(out->text, sizeof(out->text), "%.*f", d->dec, (double)v);
    return;
  }
  const limits_t lim = car_limits(p);
  out->zone = v >= lim.crit ? Z_CRIT : v >= lim.warn ? Z_WARN : v < lim.cold ? Z_COLD : Z_NONE;  // NAN: zawsze fałsz
  out->frac = fminf(fmaxf((v - d->min) / (d->max - d->min), 0), 1);
  const float r = d->step > 0 ? roundf(v / d->step) * d->step : v;
  snprintf(out->text, sizeof(out->text), "%.*f", d->dec, (double)r);
  if (out->text[0] == '-' && strspn(out->text + 1, "0.") == strlen(out->text + 1))
  {
    memmove(out->text, out->text + 1, strlen(out->text));
  }
}
