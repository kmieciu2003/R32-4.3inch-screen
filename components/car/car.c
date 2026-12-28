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
    [P_GEAR] = {T_GEAR, T_EMPTY, 0, 0, 0, 0, NAN, NAN, NAN, 0, 0, 0},
    [P_GEAR_REQ] = {T_GEAR_REQ, T_EMPTY, 0, 0, 0, 0, NAN, NAN, NAN, 0, 0, 0},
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

bool param_numeric(param_t p) { return PARAMS[p].max > PARAMS[p].min; }

static r32_field_t field_of(param_t p)
{
  static const uint8_t F[P_COUNT] = {F_RPM, F_SPEED, F_LEVER, F_OIL, F_DSG, F_COOLANT, F_VOLT, F_INTAKE, F_LOAD, F_OUTSIDE, F_LEVER, F_GEAR, F_GEAR_REQ};
  return F[p];
}

uint32_t param_fields(param_t p)
{
#define BIT(f) (1u << (f))
  if (p == P_LAUNCH)
  {
    return BIT(F_LEVER) | BIT(F_SPEED) | BIT(F_BRAKE) | BIT(F_COOLANT) | BIT(F_OIL) | BIT(F_DSG);
  }
  return BIT(field_of(p)) | (p == P_LEVER ? BIT(F_GEAR) : p == P_GEAR || p == P_GEAR_REQ ? BIT(F_LEVER) : 0);
}

void car_set(car_t *c, r32_field_t f, float v, uint32_t now)
{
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
  float v;
  return car_get(c, field_of(p), now, &v) ? v : NAN;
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
  float v;
  if (!car_get(c, field_of(p), now, &v))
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
  const limits_t lim = car_limits(p);
  out->zone = v >= lim.crit ? Z_CRIT : v >= lim.warn ? Z_WARN : v < lim.cold ? Z_COLD : Z_NONE;  // NAN: zawsze fałsz
  out->frac = fminf(fmaxf((v - d->min) / (d->max - d->min), 0), 1);
  const float r = d->step > 0 ? roundf(v / d->step) * d->step : v;
  snprintf(out->text, sizeof(out->text), "%.*f", d->dec, (double)r);
  if (strcmp(out->text, "-0") == 0)
  {
    strcpy(out->text, "0");
  }
}
