#include "scan.h"

#include <string.h>

#define ENGINE 0x01
#define ABS 0x03
#define HALDEX 6  // indeks w SCAN_ADDR
#define DATA_LAST 255
#define DROPS_MAX 3  // tyle razy grupa może zerwać kanał
#define OUR_RX 0x304
#define PAUSE_MAX_MS 3000
#define REOPEN_MS 1000
#define CLOSE_MAX_MS 1500  // moduł może odpowiedzieć na otwarcie do 1 s później
#define BUSY_WAIT_MS 300
#define BUSY_MAX 10
#define STANDING_KMH 2.0f
#define SPEED_AGE_MS 500

const uint8_t SCAN_ADDR[SCAN_MODULES] = {0x01, 0x02, 0x03, 0x06, 0x07, 0x09, 0x0A, 0x1F, 0x20,
                                         0x21, 0x22, 0x23, 0x24, 0x25, 0x2A, 0x2C, 0x05, 0x14};

static bool after(uint32_t now, uint32_t t) { return (int32_t)(now - t) >= 0; }

void scan_init(scan_t *s, r32_t *r)
{
  memset(s, 0, sizeof(*s));
  s->r = r;
}

const scan_result_t *scan_result(const scan_t *s) { return &s->res; }

static uint8_t addr(const scan_t *s) { return SCAN_ADDR[s->res.current]; }
static scan_module_t *cur(scan_t *s) { return &s->res.m[s->res.current]; }

static void enter(scan_t *s, scan_phase_t p)
{
  s->phase = p;
  s->timed = false;
}

// Czas w fazie liczony od pierwszego scan_poll w niej (scan_start nie zna zegara).
static bool waited(scan_t *s, uint32_t now, uint32_t ms)
{
  if (!s->timed)
  {
    s->timed = true;
    s->at = now;
  }
  return after(now, s->at + ms);
}

static bool begin(scan_t *s, int module, bool clear)
{
  if (s->res.busy)
  {
    return false;
  }
  s->res.busy = true;
  s->res.clearing = clear;
  s->res.current = module;
  r32_pause_aux(s->r, true);
  enter(s, PH_PAUSE);
  return true;
}

bool scan_start(scan_t *s)
{
  if (!begin(s, 0, false))
  {
    return false;
  }
  memset(s->res.m, 0, sizeof(s->res.m));
  for (int i = 0; i < SCAN_MODULES; i++)
  {
    s->res.m[i].state = SCAN_WAIT;
  }
  return true;
}

bool scan_clear(scan_t *s, int module)
{
  if (module < 0 || module >= SCAN_MODULES || !begin(s, module, true))
  {
    return false;
  }
  s->before = s->res.m[module];
  s->before.clear_failed = false;
  cur(s)->state = SCAN_WAIT;
  return true;
}

bool scan_data(scan_t *s)
{
  if (!begin(s, HALDEX, false))
  {
    return false;
  }
  s->res.reading = true;
  s->res.data = SCAN_WAIT;
  s->res.group = 1;
  s->res.groups = 0;
  s->drops = 0;
  return true;
}

// Koniec pracy z modułem: wynik i zamknięcie kanału.
static void finish(scan_t *s, scan_state_t st)
{
  if (s->res.reading)
  {
    s->res.data = st;
    tp20_close(&s->tp);
    enter(s, PH_CLOSE);
    return;
  }
  scan_module_t *m = cur(s);
  const bool failed = s->res.clearing && (!s->cleared || s->refused);
  if (st != SCAN_OK)
  {
    m->n = 0;
    if (failed && s->before.state == SCAN_OK)
    {
      *m = s->before;  // kasowanie nie doszło do skutku: dawne kody nadal obowiązują
      st = SCAN_OK;
    }
  }
  m->state = st;
  m->clear_failed = failed;
  tp20_close(&s->tp);
  enter(s, PH_CLOSE);
}

static bool standing(const scan_t *s, uint32_t now)
{
  float v;
  return r32_speed(s->r, now, SPEED_AGE_MS, &v) && v <= STANDING_KMH;
}

static uint8_t query(const scan_t *s, uint8_t q[4])
{
  if (s->stage == ST_DATA)
  {
    q[0] = 0x21;
    q[1] = (uint8_t)s->res.group;
    return 2;
  }
  static const uint8_t Q[4][4] = {{0x10, 0x89}, {0x14, 0xFF, 0x00}, {0x18, 0x02, 0xFF, 0x00}, {0x18, 0x00, 0xFF, 0x00}};
  static const uint8_t N[4] = {2, 3, 4, 4};
  memcpy(q, Q[s->stage], 4);
  return N[s->stage];
}

static void next_group(scan_t *s)
{
  if (s->res.group == DATA_LAST)
  {
    finish(s, SCAN_OK);
    return;
  }
  s->res.group++;
}

// Odpowiedź na bieżące zapytanie (bez „zajęty").
static void answered(scan_t *s, const uint8_t *resp, int len, uint32_t now)
{
  uint8_t q[4];
  query(s, q);
  const kwp_status_t st = kwp_classify(resp, len, q[0]);
  switch (s->stage)
  {
  case ST_SESSION:
    if (st != KWP_OK)
    {
      finish(s, SCAN_ERROR);
      return;
    }
    s->stage = s->res.reading ? ST_DATA : s->res.clearing ? ST_CLEAR : ST_READ;
    return;
  case ST_DATA:
    if (st == KWP_OK && len > 2)
    {
      s->res.groups++;
      r32_raw(s->r, RAW_HALDEX, resp, len, now);
    }
    next_group(s);  // odmowa: takiej grupy nie ma
    return;
  case ST_CLEAR:
    s->cleared = true;
    s->refused = st != KWP_OK;
    s->stage = ST_READ;  // także po odmowie: ekran pokazuje, co naprawdę jest w pamięci
    return;
  case ST_READ:
    if (st == KWP_REJECT && (resp[2] == 0x12 || resp[2] == 0x31))
    {
      s->stage = ST_READ_SAE;
      return;
    }
    break;
  case ST_READ_SAE:
    break;
  }
  scan_module_t *m = cur(s);
  const int n = dtc_parse(resp, len, s->stage == ST_READ_SAE, m->code, SCAN_CODES);
  if (n < 0)
  {
    finish(s, SCAN_ERROR);
    return;
  }
  m->n = n;
  finish(s, SCAN_OK);
}

// Silnik: zapytania idą w jego otwartym kanale, który dalej czyta wartości.
static void talk_engine(scan_t *s, uint32_t now)
{
  if (!s->asked)
  {
    uint8_t q[4];
    const uint8_t n = query(s, q);
    s->asked = r32_engine_ask(s->r, q, n);
    return;
  }
  const uint8_t *resp;
  int len;
  bool failed;
  if (!r32_engine_answer(s->r, &resp, &len, &failed))
  {
    return;
  }
  s->asked = false;
  if (failed)
  {
    finish(s, r32_up(s->r, R32_ENGINE) ? SCAN_ERROR : SCAN_SILENT);
    return;
  }
  answered(s, resp, len, now);
}

static void talk(scan_t *s, uint32_t now)
{
  if (s->tp.state == TP20_DONE && s->asked)
  {
    s->asked = false;
    int len;
    const uint8_t *resp = tp20_response(&s->tp, &len);
    if (len >= 3 && resp[0] == 0x7F && resp[2] == 0x21)
    {
      if (++s->busy > BUSY_MAX)
      {
        finish(s, SCAN_ERROR);
        return;
      }
      s->at = now + BUSY_WAIT_MS;
      return;
    }
    s->busy = 0;
    answered(s, resp, len, now);
    if (s->phase != PH_TALK)
    {
      return;
    }
  }
  if (!s->asked && after(now, s->at))
  {
    uint8_t q[4];
    const uint8_t n = query(s, q);
    s->asked = tp20_request(&s->tp, q, n, now);
  }
}

static void step(scan_t *s, uint32_t now)
{
  const bool engine = addr(s) == ENGINE;
  if ((addr(s) == ABS || s->res.reading) && (s->phase == PH_BEGIN || s->phase == PH_OPEN || s->phase == PH_TALK || s->phase == PH_REOPEN) &&
      !standing(s, now))
  {
    finish(s, SCAN_SKIPPED);
    return;
  }
  switch (s->phase)
  {
  case PH_IDLE:
    return;
  case PH_PAUSE:
    if (r32_aux_closed(s->r) || waited(s, now, PAUSE_MAX_MS))
    {
      enter(s, PH_BEGIN);
    }
    return;
  case PH_BEGIN:
    s->reopened = s->asked = s->cleared = s->refused = false;
    s->busy = 0;
    tp20_init(&s->tp, addr(s), OUR_RX);
    if (engine)
    {
      s->stage = s->res.clearing ? ST_CLEAR : ST_READ;
      enter(s, PH_TALK);
      return;
    }
    s->stage = ST_SESSION;
    tp20_open(&s->tp, now);
    enter(s, PH_OPEN);
    return;
  case PH_OPEN:
    if (s->tp.state == TP20_READY)
    {
      enter(s, PH_TALK);
      s->at = now;
    }
    else if (s->tp.state == TP20_FAILED)
    {
      const bool silent = strcmp(s->tp.error, "no answer from the module") == 0;
      if (silent || s->reopened)
      {
        finish(s, silent ? SCAN_SILENT : SCAN_ERROR);
        return;
      }
      enter(s, PH_REOPEN);  // moduł jest, ale np. trzyma jeszcze stary kanał
    }
    return;
  case PH_REOPEN:
    if (waited(s, now, REOPEN_MS))
    {
      s->reopened = true;
      tp20_open(&s->tp, now);
      enter(s, PH_OPEN);
    }
    return;
  case PH_TALK:
    if (engine)
    {
      talk_engine(s, now);
    }
    else if (s->tp.state == TP20_FAILED && s->stage == ST_DATA && s->drops < DROPS_MAX)
    {
      s->drops++;  // ta grupa zrywa kanał: dalej od następnej, w nowym
      next_group(s);
      if (s->phase == PH_TALK)
      {
        tp20_close(&s->tp);
        s->stage = ST_SESSION;
        s->asked = s->reopened = false;
        s->busy = 0;
        enter(s, PH_REOPEN);
      }
    }
    else if (s->tp.state == TP20_FAILED)
    {
      finish(s, SCAN_ERROR);
    }
    else
    {
      talk(s, now);
    }
    return;
  case PH_CLOSE:
    if (tp20_closing(&s->tp) && !waited(s, now, CLOSE_MAX_MS))
    {
      return;
    }
    if (!s->res.clearing && !s->res.reading && s->res.current + 1 < SCAN_MODULES)
    {
      s->res.current++;
      enter(s, PH_BEGIN);
      return;
    }
    s->res.busy = s->res.clearing = s->res.reading = false;
    enter(s, PH_IDLE);
    r32_pause_aux(s->r, false);
    return;
  }
}

void scan_rx(scan_t *s, const tp20_frame_t *f, uint32_t now)
{
  if (s->phase != PH_IDLE)
  {
    tp20_rx(&s->tp, f, now);
  }
}

bool scan_poll(scan_t *s, uint32_t now, tp20_frame_t *out)
{
  if (s->phase == PH_IDLE)
  {
    return false;
  }
  step(s, now);
  return tp20_poll(&s->tp, now, out);
}

void scan_link_down(scan_t *s)
{
  if (s->phase == PH_IDLE || s->phase == PH_PAUSE || addr(s) == ENGINE)
  {
    return;  // silnik: zapytanie kończy r32_link_down
  }
  tp20_init(&s->tp, addr(s), OUR_RX);
  if (s->phase != PH_CLOSE && s->phase != PH_BEGIN)
  {
    finish(s, SCAN_ERROR);
  }
}
