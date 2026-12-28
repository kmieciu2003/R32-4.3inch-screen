#pragma once
// Symulowane moduły auta (TP 2.0 + KWP) dla testów harmonogramu i skanu błędów. Bajty grup ze skanu Golfa R32.
#include "r32.h"
#include "check.h"
#include <math.h>
#include <string.h>

typedef struct {
  uint8_t module;
  bool silent, refuse;        // nie odpowiada / odmawia kanału (D8)
  bool open;                  // jeden kanał naraz: drugi dostaje D7
  uint16_t to_us, from_us;
  uint8_t seq;
  int busy_group, busy_left;  // 7F 21 21 tyle razy na tę grupę
  int busy_dtc;               // 7F 18 21 tyle razy
  int reject_group;           // 7F 21 12
  int mute_group;             // na tę nie odpowiada wcale
  bool sae;                   // zna tylko 18 00 (silnik)
  int parts;                  // odpowiedź na błędy w tylu wiadomościach (bit 15)
  bool refuse_clear, silent_clear;
  uint8_t dtc[60];            // trójki: kod, kod, status
  int dtc_n;
  int opened;                 // ile razy otwarto kanał
} sim_t;

#define SIMS 18
#define LOG_MAX 60000
static struct { uint32_t t; tp20_frame_t f; } s_log[LOG_MAX];
static int s_log_n;
static struct { uint32_t t; tp20_frame_t f; } s_due[256];
static int s_due_n;
static sim_t s_sim[SIMS];
static int s_kmh;
static uint8_t s_oil, s_shaft[3];  // grupa 8 DSG: silnik, wałek 1, wałek 2, po 32 obr
static char s_lever[2], s_lever0[2], s_target, s_fis;
static struct { float v; int n; uint32_t t; } s_val[F_COUNT];
static uint32_t s_now;

static void on_value(void *ctx, r32_field_t f, float v)
{
  (void)ctx;
  s_val[f].v = v;
  s_val[f].n++;
  s_val[f].t = s_now;
}

static sim_t *sim(uint8_t module)
{
  for (int i = 0; i < SIMS; i++) if (s_sim[i].module == module) return &s_sim[i];
  return NULL;
}

static void sim_reset(void)
{
  static const uint8_t ADDR[SIMS] = {0x01, 0x02, 0x03, 0x06, 0x07, 0x09, 0x0A, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x2A, 0x2C, 0x05, 0x14};
  memset(s_sim, 0, sizeof(s_sim));
  memset(s_val, 0, sizeof(s_val));
  for (int i = 0; i < SIMS; i++) { s_sim[i].module = ADDR[i]; s_sim[i].busy_group = s_sim[i].reject_group = -1; }
  sim(0x01)->sae = true;
  s_log_n = s_due_n = 0;
  s_now = 0;
  s_kmh = 50;
  s_oil = 140;
  s_shaft[0] = 19; s_shaft[1] = 18; s_shaft[2] = 17;
  memcpy(s_lever, " D", 2); memcpy(s_lever0, " D", 2);
  s_target = '3'; s_fis = 'D';
}

static void answer(uint32_t now, uint32_t id, int n, const uint8_t *d)
{
  if (s_due_n >= 256) { CHECK(!"za dużo odpowiedzi w drodze"); return; }
  s_due[s_due_n].t = now + 2;
  s_due[s_due_n].f.id = id;
  s_due[s_due_n].f.len = (uint8_t)n;
  memcpy(s_due[s_due_n++].f.d, d, n);
}

static void message_x(sim_t *s, uint32_t now, const uint8_t *p, int n, bool more)
{
  uint8_t buf[96] = {(uint8_t)((n >> 8) | (more ? 0x80 : 0)), (uint8_t)n};
  memcpy(buf + 2, p, n);
  for (int i = 0; i < n + 2; i += 7)
  {
    const int k = n + 2 - i < 7 ? n + 2 - i : 7;
    uint8_t d[8] = {(uint8_t)((i + 7 >= n + 2 ? 0x30 : 0x20) | s->seq)};
    memcpy(d + 1, buf + i, k);
    s->seq = (s->seq + 1) & 0x0F;
    answer(now, s->to_us, k + 1, d);
  }
}
#define SAY(...) do { const uint8_t m_[] = {__VA_ARGS__}; message_x(s, now, m_, sizeof(m_), false); } while (0)

static void group_answer(sim_t *s, uint32_t now, uint8_t g)
{
  if (g == s->busy_group && s->busy_left > 0) { s->busy_left--; SAY(0x7F, 0x21, 0x21); return; }
  if (g == s->reject_group) { SAY(0x7F, 0x21, 0x12); return; }
  switch (s->module << 8 | g)
  {
  case 0x0101: SAY(0x61, 1, 0x01, 200, 15, 0x05, 10, 179, 0x14, 100, 126, 0x14, 100, 125); break;   // 600 obr, 79 °C
  case 0x0102: SAY(0x61, 2, 0x01, 200, 15, 0x21, 100, 42, 0x0F, 41, 6, 0x19, 43, 2); break;           // 42 %, 2,46 ms, 3,08 g/s
  case 0x0103: SAY(0x61, 3, 0x01, 200, 15, 0x19, 43, 2, 0x21, 255, 51, 0x1B, 75, 135); break;        // 20 %, 5,25 st.
  case 0x0170: SAY(0x61, 112, 0x05, 50, 144, 0x05, 50, 145, 0x25, 0, 0, 0x25, 0, 0); break;          // 220 i 225 °C
  case 0x0171: SAY(0x61, 113, 0x01, 200, 15, 0x21, 133, 19, 0x21, 255, 0, 0x12, 125, 196); break;    // 980 mbar
  case 0x0208: SAY(0x61, 8, 0x01, 160, s_shaft[0], 0x01, 160, s_shaft[1], 0x01, 160, s_shaft[2], 0x01, 80, 0); break;        // 576 i 544 obr
  case 0x0104: SAY(0x61, 4, 0x01, 200, 15, 0x15, 70, 189, 0x05, 10, 179, 0x05, 10, 133); break;     // 13,23 V, 33 °C
  case 0x0105: SAY(0x61, 5, 0x01, 200, 15, 0x21, 133, 20, 0x07, 100, (uint8_t)s_kmh, 0x25, 0, 5); break;
  case 0x0142: SAY(0x61, 66, 0x25, 0, 0, 0x10, 3, 3, 0x25, 0, 0, 0x25, 0, 0); break;                // hamulec 3
  case 0x0703: SAY(0x61, 3, 0x25, 0, 0, 0x25, 0, 0, 0x05, 20, s_oil, 0x25, 0, 0); break;             // olej 80
  case 0x0702: SAY(0x61, 2, 0x25, 0, 0, 0x13, 100, 22, 0x25, 0, 0, 0x05, 10, 112); break;               // 12 °C
  case 0x0213: SAY(0x61, 19, 0x05, 10, 185, 0x1A, 0, 67, 0x1A, 0, 64); break;                                      // DSG 85
  case 0x0214: SAY(0x61, 20, 0x11, ' ', (uint8_t)s_target, 0x11, ' ', '4', 0x11, ' ', '3'); break;
  case 0x0202: SAY(0x61, 2, 0x11, (uint8_t)s_lever0[0], (uint8_t)s_lever0[1], 0x11, (uint8_t)s_lever[0],
                   (uint8_t)s_lever[1], 0x25, 0, 0, 0x11, ' ', (uint8_t)s_fis); break;
  case 0x0A01: SAY(0x61, 1, 0x05, 10, 130, 0x06, 100, 135, 0x25, 0, 0, 0x25, 0, 0); break;
  case 0x0A7D: SAY(0x61, 125, 0x25, 0, 1, 0x25, 0, 1, 0x25, 0, 1, 0x25, 0, 1); break;
  case 0x0AFF: SAY(0x61, 255, 0x01, 1, 1); break;
  default:
    if (s->mute_group == g) break;
    SAY(0x7F, 0x21, 0x12);
  }
}

static void dtc_answer(sim_t *s, uint32_t now)
{
  if (s->parts > 1)
  {
    const uint8_t head[] = {0x58, (uint8_t)(s->dtc_n / 3)};
    message_x(s, now, head, 2, true);
    for (int i = 0; i < s->dtc_n; i += 3)
    {
      const uint8_t m[] = {0x58, s->dtc[i], s->dtc[i + 1], s->dtc[i + 2]};
      message_x(s, now, m, 4, i + 3 < s->dtc_n);
    }
    return;
  }
  uint8_t m[64] = {0x58, (uint8_t)(s->dtc_n / 3)};
  memcpy(m + 2, s->dtc, s->dtc_n);
  message_x(s, now, m, 2 + s->dtc_n, false);
}

static void sim_take(uint32_t now, const tp20_frame_t *f)
{
  for (int i = 0; i < SIMS; i++)
  {
    sim_t *s = &s_sim[i];
    if (s->silent) continue;
    if (f->id == 0x200 && f->d[0] == s->module)
    {
      const uint16_t rx = (uint16_t)(f->d[4] | (f->d[5] << 8)), tx = (uint16_t)(0x740 + s->module);
      const bool no = s->refuse || s->open;
      const uint8_t d[7] = {0x00, no ? 0xD8 : 0xD0, (uint8_t)rx, (uint8_t)(rx >> 8), (uint8_t)tx, (uint8_t)(tx >> 8), 0x01};
      answer(now, 0x200u + s->module, 7, d);
      if (no) continue;
      s->to_us = rx; s->from_us = tx; s->seq = 0; s->open = true; s->opened++;
    }
    else if (s->open && f->id == s->from_us)
    {
      const uint8_t b0 = f->d[0];
      if (b0 == 0xA8) { s->open = false; continue; }
      if (b0 == 0xA0 || b0 == 0xA3)
      {
        const uint8_t d[6] = {0xA1, 0x0F, 0x8A, 0xFF, 0x32, 0xFF};
        answer(now, s->to_us, 6, d);
      }
      else if ((b0 & 0xF0) == 0x10)
      {
        const uint8_t ack = (uint8_t)(0xB0 | ((b0 + 1) & 0x0F));
        answer(now, s->to_us, 1, &ack);
        switch (f->d[3])
        {
        case 0x10: SAY(0x50, 0x89); break;
        case 0x21: group_answer(s, now, f->d[4]); break;
        case 0x18:
          if (s->busy_dtc > 0) { s->busy_dtc--; SAY(0x7F, 0x18, 0x21); }
          else if (s->sae && f->d[4] == 0x02) SAY(0x7F, 0x18, 0x12);
          else dtc_answer(s, now);
          break;
        case 0x14:
          if (s->silent_clear) break;
          if (s->refuse_clear) { SAY(0x7F, 0x14, 0x22); break; }
          s->dtc_n = 0;
          SAY(0x54, 0xFF, 0x00);
          break;
        default: SAY(0x7F, f->d[3], 0x11);
        }
      }
    }
  }
}

static void sent(uint32_t now, const tp20_frame_t *f)
{
  if (s_log_n < LOG_MAX) { s_log[s_log_n].t = now; s_log[s_log_n++].f = *f; }
  sim_take(now, f);
}

// Kolejna odpowiedź, która już doszła; false, gdy nie ma.
static bool arrived(uint32_t now, tp20_frame_t *f)
{
  for (int i = 0; i < s_due_n; i++)
    if (s_due[i].t <= now)
    {
      *f = s_due[i].f;
      memmove(&s_due[i], &s_due[i + 1], sizeof(s_due[0]) * (--s_due_n - i));
      return true;
    }
  return false;
}

// Numery grup, o które zapytano moduł, po kolei.
static int requests(uint8_t module, uint8_t *groups, uint32_t *times, int max)
{
  int n = 0;
  for (int i = 0; i < s_log_n && n < max; i++)
  {
    const tp20_frame_t *f = &s_log[i].f;
    if (f->id == 0x740u + module && (f->d[0] & 0xF0) == 0x10 && f->len >= 5 && f->d[3] == 0x21)
    {
      if (groups) groups[n] = f->d[4];
      if (times) times[n] = s_log[i].t;
      n++;
    }
  }
  return n;
}

__attribute__((unused)) static int count_group(uint8_t module, uint8_t group)
{
  static uint8_t g[5000];
  int c = 0;
  const int n = requests(module, g, NULL, 5000);
  for (int i = 0; i < n; i++) c += g[i] == group;
  return c;
}

__attribute__((unused)) static int setups(uint8_t module, uint32_t *times, int max)
{
  int n = 0;
  for (int i = 0; i < s_log_n && n < max; i++)
    if (s_log[i].f.id == 0x200 && s_log[i].f.d[0] == module) { if (times) times[n] = s_log[i].t; n++; }
  return n;
}
