// Based on nDash, Copyright (c) 2026 Light-r4y, MIT License
#include "r32.h"

#include <math.h>
#include <string.h>

#define RETRY_MS 2000
#define BUSY_WAIT_MS 300
#define BUSY_MAX 10
#define AUX_EVERY_MS 300      // wolne grupy zegarów i DSG; podtrzymuje też kanał (zamyka się po ~1 s ciszy)
#define SLOW_EVERY 3          // wolna grupa silnika co tyle obiegów (gdy trwa log: w każdym)
#define ASK_TIMEOUT_MS 3500
#define TEMP_MIN -45          // °C; niżej to nie pomiar, np. olej -60 przed uruchomieniem silnika
#define RATIO_AGE_MS 1000     // starsze obroty albo prędkość nie mówią, jaki jest bieg

#define BIT(f) (1u << (f))
#define GEAR_BITS (BIT(F_LEVER) | BIT(F_GEAR) | BIT(F_GEAR_REQ) | BIT(F_GEAR_NEXT))
#define TEMP_BITS (BIT(F_DSG) | BIT(F_DSG2) | BIT(F_DSG3))
#define SHAFT_BITS (BIT(F_SLIP) | BIT(F_SHAFT1) | BIT(F_SHAFT2))
#define TANK_BITS (BIT(F_OUTSIDE) | BIT(F_TANK))

static const struct { uint8_t module; uint16_t our_rx; } CHANNELS[R32_CHANNELS] = {{0x01, 0x300}, {0x07, 0x303}, {0x02, 0x302}};

// Grupa [pole] -> wartość (README PiCAN, „Używane pola"); dźwignia i bieg osobno w publish().
static const struct { uint8_t ch, group, field, out; } FIELDS[] = {
    {R32_ENGINE, 1, 0, F_RPM},    {R32_ENGINE, 1, 1, F_COOLANT}, {R32_ENGINE, 5, 2, F_SPEED},
    {R32_ENGINE, 4, 1, F_VOLT},   {R32_ENGINE, 4, 3, F_INTAKE},  {R32_ENGINE, 2, 1, F_LOAD},
    {R32_ENGINE, 66, 1, F_BRAKE}, {R32_CLUSTER, 3, 2, F_OIL},    {R32_CLUSTER, 2, 3, F_OUTSIDE},
    {R32_DSG, 19, 0, F_DSG},      {R32_ENGINE, 2, 2, F_INJ},     {R32_ENGINE, 2, 3, F_MAF},
    {R32_ENGINE, 1, 2, F_TRIM1},  {R32_ENGINE, 1, 3, F_TRIM2},
    // Do logu: znaczenie ze skanu na postoju i opisów VCDS, do potwierdzenia w jeździe.
    {R32_ENGINE, 3, 2, F_THROTTLE}, {R32_ENGINE, 3, 3, F_IGN},   {R32_ENGINE, 112, 0, F_EGT1},
    {R32_ENGINE, 112, 1, F_EGT2}, {R32_ENGINE, 113, 3, F_BARO},  {R32_CLUSTER, 2, 1, F_TANK},
    {R32_DSG, 19, 1, F_DSG2},     {R32_DSG, 19, 2, F_DSG3},      {R32_DSG, 8, 1, F_SHAFT1},
    {R32_DSG, 8, 2, F_SHAFT2},
};

static bool after(uint32_t now, uint32_t t) { return (int32_t)(now - t) >= 0; }

static uint32_t wanted_bits(const r32_t *r) { return r->log_all ? BIT(F_COUNT) - 1 : r->visible; }

void r32_want(r32_t *r, uint32_t visible, bool log_all)
{
  r->visible = visible;
  r->log_all = log_all;
  const uint32_t w = wanted_bits(r);
  r->ch[R32_ENGINE].wanted = true;
  r->ch[R32_CLUSTER].wanted = !r->paused && (w & (BIT(F_OIL) | TANK_BITS));
  r->ch[R32_DSG].wanted = !r->paused && (w & (GEAR_BITS | TEMP_BITS | SHAFT_BITS));
}

void r32_init(r32_t *r, r32_value_fn cb, void *ctx)
{
  memset(r, 0, sizeof(*r));
  r->cb = cb;
  r->ctx = ctx;
  for (int i = 0; i < R32_CHANNELS; i++)
  {
    tp20_init(&r->ch[i].tp, CHANNELS[i].module, CHANNELS[i].our_rx);
  }
  r32_want(r, 0, false);
}

void r32_pause_aux(r32_t *r, bool on)
{
  r->paused = on;
  r32_want(r, r->visible, r->log_all);
}

bool r32_aux_closed(const r32_t *r)
{
  for (int i = R32_CLUSTER; i <= R32_DSG; i++)
  {
    if (r->ch[i].active || tp20_closing(&r->ch[i].tp))
    {
      return false;
    }
  }
  return true;
}

bool r32_up(const r32_t *r, int channel) { return r->ch[channel].session; }

bool r32_speed(const r32_t *r, uint32_t now, uint32_t max_age_ms, float *kmh)
{
  if (!r->has_speed || now - r->speed_at > max_age_ms)
  {
    return false;
  }
  *kmh = r->speed;
  return true;
}

bool r32_engine_ask(r32_t *r, const uint8_t *q, uint8_t n)
{
  if (r->ask != ASK_NONE || n > sizeof(r->ask_q))
  {
    return false;
  }
  memcpy(r->ask_q, q, n);
  r->ask_n = n;
  r->ask_timed = false;
  r->ask = ASK_PENDING;
  return true;
}

bool r32_engine_answer(r32_t *r, const uint8_t **resp, int *len, bool *failed)
{
  if (r->ask != ASK_DONE && r->ask != ASK_FAILED)
  {
    return false;
  }
  *failed = r->ask == ASK_FAILED;
  *resp = r->ask_resp;
  *len = *failed ? 0 : r->ask_len;
  r->ask = ASK_NONE;
  return true;
}

void r32_rx(r32_t *r, const tp20_frame_t *f, uint32_t now)
{
  for (int i = 0; i < R32_CHANNELS; i++)
  {
    tp20_rx(&r->ch[i].tp, f, now);
  }
}

// Grupy o nieznanym jeszcze znaczeniu, czytane tylko do surowego logu; każda odpowiadała w skanie auta.
// Bez silnika 17 (zerwała wtedy połączenie) i 80-82 (teksty). 20 i 21 to najpewniej cofanie zapłonu cylindrów.
static uint8_t engine_survey(uint32_t i)
{
  static const uint8_t REST[] = {6,  7,  8,  9,  10, 11, 14, 15, 16, 22,  23,  24,  26,  27,  28,  31,  32,  33,  34,  54,  55,  56,  60,  61,  62,  76,  77,
                                 78, 79, 90, 91, 93, 94, 95, 99, 100, 101, 102, 104, 110, 114, 115, 116, 117, 118, 119, 120, 122, 123, 124, 125};
  return i % 2 ? REST[i / 2 % sizeof(REST)] : i / 2 % 2 ? 21 : 20;
}

static uint8_t dsg_survey(uint32_t i)
{
  static const uint8_t REST[] = {3, 4, 5, 6, 7, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 30};
  return REST[i % sizeof(REST)];
}

// Silnik: 1, 1, 5, [66 dla LAUNCH na ekranie], [2 dla logu], a co SLOW_EVERY obiegów jedna wolna grupa.
// Log dokłada w każdym obiegu jedną nieznaną. Przy logu wolnych jest więcej, więc idą w każdym obiegu: inaczej wracałyby później niż po CAR_MAX_AGE_MS.
static uint8_t engine_group(const r32_t *r, r32_chan_t *c)
{
  const uint32_t w = wanted_bits(r);
  const bool brake = r->visible & BIT(F_BRAKE);
  uint8_t slow[6], fast[5] = {1, 1, 5};
  uint32_t n = 0, nf = 3;
  if (brake) fast[nf++] = 66;
  if (r->log_all) fast[nf++] = 2;
  if (w & (BIT(F_VOLT) | BIT(F_INTAKE))) slow[n++] = 4;
  if ((w & (BIT(F_LOAD) | BIT(F_MAF) | BIT(F_INJ))) && !r->log_all) slow[n++] = 2;
  if (w & (BIT(F_THROTTLE) | BIT(F_IGN))) slow[n++] = 3;
  if (w & (BIT(F_EGT1) | BIT(F_EGT2))) slow[n++] = 112;
  if (w & BIT(F_BARO)) slow[n++] = 113;
  if ((w & BIT(F_BRAKE)) && !brake) slow[n++] = 66;
  const uint32_t round = nf * (r->log_all ? 1 : SLOW_EVERY) + (n ? 1 : 0) + (r->log_all ? 1 : 0), k = c->turn % round;
  if (r->log_all && k == round - 1)
  {
    return engine_survey(c->turn / round);
  }
  return n && k == nf * (r->log_all ? 1 : SLOW_EVERY) ? slow[c->turn / round % n] : fast[k % nf];
}

static uint8_t group_of(const r32_t *r, r32_chan_t *c, int idx, bool *paced)
{
  const uint32_t w = wanted_bits(r);
  *paced = idx == R32_CLUSTER;
  if (idx == R32_ENGINE)
  {
    return engine_group(r, c);
  }
  if (idx == R32_CLUSTER)
  {
    const bool oil = w & BIT(F_OIL), out = w & TANK_BITS;
    return oil && (!out || c->turn % 2 == 0) ? 3 : 2;
  }
  if (!(w & GEAR_BITS))
  {
    *paced = true;
    return 19;
  }
  if (!(w & (TEMP_BITS | SHAFT_BITS)))
  {
    return c->turn % 2 ? 2 : 20;
  }
  static const uint8_t DSG[4] = {20, 2, 20, 2};
  const uint32_t k = c->turn % 5, i = c->turn / 5;
  if (k == 4 && r->log_all)
  {
    return i % 4 == 0 ? 19 : i % 4 == 2 ? dsg_survey(i / 4) : 8;
  }
  return k < 4 ? DSG[k] : (w & SHAFT_BITS) && (!(w & TEMP_BITS) || i % 4) ? 8 : 19;
}

static void dropped(r32_t *r, int idx, const char *why, uint32_t now)
{
  r32_chan_t *c = &r->ch[idx];
  c->error = why;
  c->errors++;
  c->active = c->session = c->asked = false;
  c->service = 0;
  c->busy = 0;
  c->retry_at = now + RETRY_MS;
  if (idx == R32_ENGINE && r->ask == ASK_PENDING)
  {
    r->ask = ASK_FAILED;
  }
}

static void give_up(r32_t *r, int idx, const char *why, uint32_t now)
{
  tp20_close(&r->ch[idx].tp);  // A8 wyjdzie z następnymi r32_poll
  dropped(r, idx, why, now);
}

static float ratio_gear(float rpm, float speed)
{
  static const float RATIOS[6] = {130, 79, 54, 43, 32, 25.5f};  // obr/min na km/h, zmierzone w aucie
  const float ratio = rpm / speed;
  int best = 0;
  for (int i = 1; i < 6; i++)
  {
    if (fabsf(ratio - RATIOS[i]) < fabsf(ratio - RATIOS[best]))
    {
      best = i;
    }
  }
  return fabsf(ratio - RATIOS[best]) / RATIOS[best] < 0.08f ? best + 1 : 0;
}

static float gear_char(char ch)
{
  return ch >= '1' && ch <= '6' ? ch - '0' : ch == 'R' ? -1 : ch == 'N' || ch == 'P' ? 0 : NAN;
}

static bool open_clutches(char shown) { return shown == 'N' || shown == 'P'; }

float r32_gear(const char *shown, const char *target, float rpm, float speed, int *hold)
{
  const char s = shown[0] && shown[1] ? shown[1] : 0, t = target[0] && target[1] ? target[1] : 0;
  if (open_clutches(s))
  {
    *hold = 0;  // zadany mówi tu tylko, co jest przygotowane (na postoju R)
    return 0;
  }
  if (s >= '1' && s <= '6')
  {
    *hold = s - '0';  // M: FIS pokazuje załączony
    return *hold;
  }
  if (speed > 8 && rpm > 0)
  {
    const float g = ratio_gear(rpm, speed);
    if (g > 0)
    {
      *hold = (int)g;
    }
    if (*hold)
    {
      return *hold;
    }
  }
  *hold = 0;
  return gear_char(t);
}

static void field_text(const kwp_field_t *f, char out[3])
{
  const bool ok = f->f == 0x11 && f->a >= 32 && f->a < 127 && f->b >= 32 && f->b < 127;
  out[0] = ok ? (char)f->a : 0;
  out[1] = ok ? (char)f->b : 0;
  out[2] = 0;
}

static int lever_code(const char t[3])
{
  if (t[0] == 'T' && t[1] == 'T')
  {
    return LEVER_M;
  }
  static const char CODES[] = "PRNDS";
  const char *p = t[0] == ' ' && t[1] ? strchr(CODES, t[1]) : NULL;
  return p ? (int)(p - CODES) : -1;
}

static void publish(r32_t *r, int idx, uint8_t group, const uint8_t *resp, int len, uint32_t now)
{
  kwp_field_t f[4];
  const int n = kwp_parse_group(resp, len, group, f, 4);
  for (size_t i = 0; i < sizeof(FIELDS) / sizeof(FIELDS[0]); i++)
  {
    if (FIELDS[i].ch != idx || FIELDS[i].group != group || FIELDS[i].field >= n || !f[FIELDS[i].field].ok)
    {
      continue;
    }
    const float v = f[FIELDS[i].field].v;
    if (f[FIELDS[i].field].f == 0x05 && v < TEMP_MIN)
    {
      continue;
    }
    if (FIELDS[i].out == F_RPM)
    {
      r->rpm = v;
      r->rpm_at = now;
      r->has_rpm = true;
    }
    if (FIELDS[i].out == F_SPEED)
    {
      r->speed = v;
      r->speed_at = now;
      r->has_speed = true;
    }
    r->cb(r->ctx, FIELDS[i].out, v);
  }
  // Poślizg tylko przy załączonym biegu równym zadanemu: w trakcie zmiany nie wiadomo, które sprzęgło pracuje.
  // Wałek 1 to biegi 1, 3, 5 i R, wałek 2 to 2, 4, 6 (sprawdzone na nagraniu z jazdy).
  if (idx == R32_DSG && group == 8 && n >= 3 && r->gear != 0 && r->gear == gear_char(r->target[1]))
  {
    const kwp_field_t *shaft = &f[r->gear < 0 || (int)r->gear % 2 ? 1 : 2];
    if (f[0].ok && shaft->ok)
    {
      r->cb(r->ctx, F_SLIP, f[0].v - shaft->v);
    }
  }
  if (idx != R32_DSG || (group != 20 && group != 2))
  {
    return;
  }
  if (group == 20 && n >= 1)
  {
    field_text(&f[0], r->target);
    const float req = open_clutches(r->shown[1]) ? 0 : gear_char(r->target[1]);
    if (!isnan(req))
    {
      r->cb(r->ctx, F_GEAR_REQ, req);
    }
    char next[3] = "";
    if (n >= 2)
    {
      field_text(&f[1], next);
    }
    if (!isnan(gear_char(next[1])))
    {
      r->cb(r->ctx, F_GEAR_NEXT, gear_char(next[1]));  // przygotowany na drugim sprzęgle
    }
  }
  else if (group == 2 && n >= 4)
  {
    char lever[3];
    field_text(&f[1], lever);
    field_text(&f[3], r->shown);
    const int code = lever_code(lever);
    if (code >= 0)
    {
      r->cb(r->ctx, F_LEVER, (float)code);
    }
  }
  float g;
  if (r->has_rpm && r->has_speed && now - r->rpm_at <= RATIO_AGE_MS && now - r->speed_at <= RATIO_AGE_MS)
  {
    g = r32_gear(r->shown, r->target, r->rpm, r->speed, &r->gear_hold);
  }
  else
  {
    // Bez silnika nie wiadomo, czy zadany bieg jest już załączony: zostaje M z FIS oraz P, R, N.
    const bool number = r->target[1] >= '1' && r->target[1] <= '6';
    g = r32_gear(r->shown, number ? "" : r->target, 0, 0, &r->gear_hold);
  }
  r->gear = isnan(g) ? 0 : g;
  if (!isnan(g))
  {
    r->cb(r->ctx, F_GEAR, g);
  }
}

void r32_raw(const r32_t *r, uint8_t ch, const uint8_t *resp, int len, uint32_t now)
{
  if (r->raw != NULL && len > 2)
  {
    r32_raw_t raw = {.t = now, .ch = ch, .group = resp[1], .len = (uint8_t)(len - 2 < RAW_BYTES ? len - 2 : RAW_BYTES)};
    memcpy(raw.d, resp + 2, raw.len);
    r->raw(r->ctx, &raw);
  }
}

static void answered(r32_t *r, int idx, uint32_t now)
{
  r32_chan_t *c = &r->ch[idx];
  int len = 0;
  const uint8_t *resp = tp20_response(&c->tp, &len);
  const uint8_t service = c->service;
  const kwp_status_t st = kwp_classify(resp, len, service);
  c->service = 0;
  if (st == KWP_BUSY)
  {
    if (++c->busy > BUSY_MAX)
    {
      give_up(r, idx, "the module stays busy", now);
      return;
    }
    c->next_at = now + BUSY_WAIT_MS;  // to samo jeszcze raz
    return;
  }
  c->busy = 0;
  if (c->asked)
  {
    c->asked = false;
    if (r->ask == ASK_PENDING)
    {
      memcpy(r->ask_resp, resp, len);
      r->ask_len = len;
      r->ask = ASK_DONE;
    }
    return;
  }
  if (st == KWP_BAD || (st == KWP_REJECT && service == 0x10))
  {
    give_up(r, idx, st == KWP_BAD ? "a wrong answer" : "the module refused the session", now);
    return;
  }
  if (service == 0x10)
  {
    c->session = true;
    return;
  }
  if (st == KWP_OK)
  {
    c->reads++;
    r32_raw(r, (uint8_t)idx, resp, len, now);
    publish(r, idx, c->group, resp, len, now);
  }
  c->turn++;  // także po odmowie: takiej grupy nie ma, kanał zostaje
}

static void step(r32_t *r, int idx, uint32_t now)
{
  r32_chan_t *c = &r->ch[idx];
  tp20_t *tp = &c->tp;
  if (tp->state == TP20_FAILED && c->active)
  {
    dropped(r, idx, tp->error, now);
  }
  if (!c->wanted)
  {
    if (c->active)
    {
      tp20_close(tp);
      c->active = c->session = false;
      c->service = 0;
      c->busy = 0;
    }
    return;
  }
  if (tp->state == TP20_FAILED || tp->state == TP20_CLOSED)
  {
    if (!c->active && (c->error == NULL || after(now, c->retry_at)) && !tp20_closing(tp))
    {
      tp20_open(tp, now);
      c->active = true;
      c->next_at = now;
    }
    return;
  }
  if (tp->state == TP20_DONE && c->service)
  {
    answered(r, idx, now);
    if (!c->active)
    {
      return;
    }
  }
  if ((tp->state != TP20_READY && tp->state != TP20_DONE) || !after(now, c->next_at))
  {
    return;
  }
  uint8_t q[5] = {0x10, 0x89}, n = 2;
  bool paced = false, asked = false;
  if (c->session && idx == R32_ENGINE && r->ask == ASK_PENDING)
  {
    n = r->ask_n;
    memcpy(q, r->ask_q, n);
    asked = true;
  }
  else if (c->session)
  {
    q[0] = 0x21;
    q[1] = group_of(r, c, idx, &paced);
  }
  if (tp20_request(tp, q, n, now))
  {
    c->service = q[0];
    c->asked = asked;
    if (q[0] == 0x21)
    {
      c->group = q[1];
    }
    if (paced)
    {
      c->next_at = now + AUX_EVERY_MS;
    }
  }
}

bool r32_poll(r32_t *r, uint32_t now, tp20_frame_t *out)
{
  if (r->ask == ASK_PENDING)
  {
    if (!r->ask_timed)
    {
      r->ask_timed = true;
      r->ask_deadline = now + ASK_TIMEOUT_MS;
    }
    else if (!r->ch[R32_ENGINE].asked && after(now, r->ask_deadline))
    {
      r->ask = ASK_FAILED;
    }
  }
  for (int i = 0; i < R32_CHANNELS; i++)
  {
    step(r, i, now);
    if (tp20_poll(&r->ch[i].tp, now, out))
    {
      return true;
    }
  }
  return false;
}

void r32_link_down(r32_t *r, uint32_t now)
{
  for (int i = 0; i < R32_CHANNELS; i++)
  {
    tp20_init(&r->ch[i].tp, CHANNELS[i].module, CHANNELS[i].our_rx);
    if (r->ch[i].active)
    {
      dropped(r, i, "CAN does not send", now);
    }
  }
}
