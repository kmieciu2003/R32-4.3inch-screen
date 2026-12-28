#include "faults.h"
#include "dtc_text.h"
#include "theme.h"
#include "widgets.h"

#include <stdio.h>
#include <string.h>

#define HOLD_CLEAR_MS 2000
#define CLEAR_W 320
#define TILE_W 125
#define TILE_H 120
#define HALDEX 0x0A
#define READ_Y 396

static int s_module;
static lang_t s_lang;
static void (*s_open)(int);
static lv_obj_t *s_parent, *s_title, *s_button, *s_button_text;  // SKANUJ albo KASUJ
static lv_obj_t *s_tile[SCAN_MODULES], *s_text[SCAN_MODULES];
static lv_obj_t *s_list, *s_fill;
static lv_obj_t *s_read, *s_read_text;  // tylko Haldex: jednorazowy odczyt danych
static bool s_busy, s_fired, s_drawn;
static uint32_t s_pressed_at, s_seen;

// Suma kontrolna tego, co widać; zmiana = rysujemy od nowa.
static uint32_t mix(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }
static uint32_t fingerprint(const scan_result_t *r)
{
  uint32_t h = mix(2166136261u, (uint32_t)(r->busy | r->clearing << 1 | r->current << 2));
  h = mix(h, (uint32_t)(r->reading | r->data << 1 | r->group << 4 | r->groups << 16));
  for (int i = 0; i < SCAN_MODULES; i++)
  {
    const scan_module_t *m = &r->m[i];
    h = mix(h, (uint32_t)(m->state | m->clear_failed << 4 | m->n << 8));
    for (int k = 0; k < m->n; k++)
    {
      h = mix(h, (uint32_t)(m->code[k].code | m->code[k].status << 16 | m->code[k].sae << 24));
    }
  }
  return h;
}

typedef struct { int shown, active, hidden; } count_t;
static count_t count(const scan_module_t *m, int i)
{
  count_t c = {0};
  char num[8], pcode[8];
  for (int k = 0; k < m->n; k++)
  {
    dtc_text(&m->code[k], num, pcode);
    if (dtc_ignored(SCAN_ADDR[i], num))
    {
      c.hidden++;
      continue;
    }
    c.shown++;
    c.active += dtc_active(&m->code[k]);
  }
  return c;
}

static lv_obj_t *frame_button(int x, int w, theme_id_t color)
{
  lv_obj_t *b = button_create(s_parent, x, 12, w, 68, false);
  lv_obj_set_style_border_color(b, theme(color), 0);
  return b;
}

static void on_scan(lv_event_t *e)
{
  (void)e;
  if (!s_busy)
  {
    app_scan();
  }
}

static void on_read(lv_event_t *e)
{
  (void)e;
  if (!s_busy)
  {
    app_haldex();
  }
}

static void on_tile(lv_event_t *e) { s_open((int)(intptr_t)lv_event_get_user_data(e)); }

// KASUJ działa dopiero po HOLD_CLEAR_MS z palcem na przycisku, raz na przytrzymanie.
static void on_clear(lv_event_t *e)
{
  const lv_event_code_t code = lv_event_get_code(e);
  if (code == LV_EVENT_PRESSED)
  {
    s_pressed_at = lv_tick_get();
    s_fired = s_busy;
  }
  uint32_t held = lv_tick_elaps(s_pressed_at);
  if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST)
  {
    s_fired = true;  // PRESSING po powrocie palca niczego nie dokończy
    held = 0;
  }
  if (s_fired || s_busy)
  {
    held = 0;
  }
  if (held >= HOLD_CLEAR_MS)
  {
    s_fired = true;
    held = 0;
    app_clear(s_module);
  }
  lv_obj_set_width(s_fill, (int)(held * (CLEAR_W - 4) / HOLD_CLEAR_MS));
}

static void create_list(void)
{
  label_put(label_create(s_parent, &inter_32, theme(TH_TEXT)), tr(s_lang, T_FAULTS), &inter_32, 16, 42, LEFT);
  s_button = frame_button(548, 240, TH_ACCENT);
  s_button_text = label_create(s_button, &inter_32, theme(TH_ACCENT));
  lv_obj_add_event_cb(s_button, on_scan, LV_EVENT_CLICKED, NULL);
  for (int i = 0; i < SCAN_MODULES; i++)
  {
    lv_obj_t *t = button_create(s_parent, 12 + (i % 6) * 130, 94 + (i / 6) * 127, TILE_W, TILE_H, false);
    lv_obj_set_event_bubble(t, true);
    lv_obj_add_event_cb(t, on_tile, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    label_put(label_create(t, &inter_20, theme(TH_LABEL)), module_name(s_lang, i), &inter_20, 10, 32, LEFT);
    s_text[i] = label_create(t, &inter_32, theme(TH_SECONDARY));
    s_tile[i] = t;
  }
}

static void on_back(lv_event_t *e) { (void)e; s_open(-1); }

static void create_module(void)
{
  lv_obj_t *back = frame_button(12, 120, TH_SECONDARY);
  label_put(label_create(back, &inter_44, theme(TH_SECONDARY)), "←", &inter_44, 60, 49, MIDDLE);
  lv_obj_add_event_cb(back, on_back, LV_EVENT_CLICKED, NULL);
  label_put(label_create(s_parent, &inter_32, theme(TH_TEXT)), module_name(s_lang, s_module), &inter_32, 152, 42, LEFT);

  s_button = frame_button(468, CLEAR_W, TH_CRIT);
  lv_obj_set_press_lock(s_button, false);      // zsunięcie palca przerywa
  lv_obj_set_gesture_bubble(s_button, false);  // i nie zmienia strony
  lv_obj_set_style_clip_corner(s_button, true, 0);
  s_fill = box_create(s_button, 0, 0, 0, 64);
  lv_obj_set_style_bg_opa(s_fill, LV_OPA_40, 0);
  lv_obj_set_style_bg_color(s_fill, theme(TH_CRIT), 0);
  s_button_text = label_create(s_button, &inter_24, theme(TH_CRIT));
  static const lv_event_code_t EVENTS[] = {LV_EVENT_PRESSED, LV_EVENT_PRESSING, LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST};
  for (int i = 0; i < 4; i++)
  {
    lv_obj_add_event_cb(s_button, on_clear, EVENTS[i], NULL);
  }

  const bool haldex = SCAN_ADDR[s_module] == HALDEX;
  if (haldex)
  {
    s_read = button_create(s_parent, 12, READ_Y, 260, 72, false);
    lv_obj_set_style_border_color(s_read, theme(TH_ACCENT), 0);
    lv_obj_add_event_cb(s_read, on_read, LV_EVENT_CLICKED, NULL);
    label_put(label_create(s_read, &inter_24, theme(TH_ACCENT)), tr(s_lang, T_READ_DATA), &inter_24, 130, 45, MIDDLE);
    s_read_text = label_create(s_parent, &inter_20, theme(TH_SECONDARY));
  }
  s_list = box_create(s_parent, 12, 94, 776, haldex ? READ_Y - 94 - 8 : 386);
  lv_obj_set_scrollable(s_list, true);
  lv_obj_set_scroll_dir(s_list, LV_DIR_VER);
  lv_obj_set_clickable(s_list, true);
  lv_obj_set_event_bubble(s_list, true);
}

void faults_create(lv_obj_t *parent, int module, lang_t l, void (*open)(int))
{
  s_parent = parent;
  s_module = module;
  s_lang = l;
  s_open = open;
  s_drawn = false;
  s_fired = true;
  s_read = NULL;
  s_title = label_create(parent, &inter_20, theme(TH_SECONDARY));
  if (module < 0)
  {
    create_list();
  }
  else
  {
    create_module();
  }
}

static void update_tile(int i, const scan_module_t *m)
{
  const count_t c = count(m, i);
  char t[24];
  theme_id_t color = TH_SECONDARY, bg = TH_PANEL, border = TH_BORDER;
  const lv_font_t *f = &inter_20;
  switch (m->state)
  {
  case SCAN_NONE: strcpy(t, "—"); break;
  case SCAN_WAIT: strcpy(t, "…"); break;
  case SCAN_SILENT: snprintf(t, sizeof(t), "%s", tr(s_lang, T_NO_ANSWER)); break;
  case SCAN_SKIPPED: snprintf(t, sizeof(t), "%s", tr(s_lang, T_SKIPPED)); color = TH_WARN; break;
  case SCAN_ERROR: snprintf(t, sizeof(t), "%s", tr(s_lang, T_FAILED)); color = TH_WARN; break;
  case SCAN_OK:
    f = &inter_32;
    if (c.shown > 0)
    {
      snprintf(t, sizeof(t), "%d", c.shown);
      color = border = c.active ? TH_CRIT : TH_WARN;
      bg = c.active ? TH_CRIT_BG : TH_WARN_BG;
    }
    else if (m->clear_failed)
    {
      snprintf(t, sizeof(t), "%s", tr(s_lang, T_FAILED));
      color = TH_WARN;
    }
    else
    {
      snprintf(t, sizeof(t), "%s", tr(s_lang, T_UP));
      color = TH_ACCENT;
    }
    break;
  }
  label_put(s_text[i], t, f, 10, TILE_H - 18, LEFT);
  lv_obj_set_style_text_color(s_text[i], theme(color), 0);
  lv_obj_set_style_bg_color(s_tile[i], theme(bg), 0);
  lv_obj_set_style_border_color(s_tile[i], theme(border), 0);
}

static void update_list(const scan_result_t *r)
{
  int faults = 0, modules = 0;
  bool scanned = r->busy;
  for (int i = 0; i < SCAN_MODULES; i++)
  {
    update_tile(i, &r->m[i]);
    const int n = count(&r->m[i], i).shown;
    faults += n;
    modules += n > 0;
    scanned = scanned || r->m[i].state != SCAN_NONE;
  }
  char t[64];
  snprintf(t, sizeof(t), tr(s_lang, scanned ? T_SUMMARY : T_PRESS_SCAN), faults, modules);
  label_put(s_title, t, &inter_20, 16, 72, LEFT);
  const lv_font_t *f = &inter_32;
  snprintf(t, sizeof(t), "%s", tr(s_lang, T_SCAN));
  if (r->clearing)
  {
    snprintf(t, sizeof(t), "%s", tr(s_lang, T_CLEARING));
    f = &inter_24;
  }
  else if (r->reading)
  {
    strcpy(t, "Haldex");
  }
  else if (r->busy)
  {
    snprintf(t, sizeof(t), "%d/%d", r->current + 1, SCAN_MODULES);
  }
  label_put(s_button_text, t, f, 120, 45, MIDDLE);
}

// Karta z zawijanym tekstem; oddaje jej dół.
static lv_obj_t *card(int *y, int head, const char *text)
{
  lv_point_t size;
  lv_text_get_size(&size, text, &inter_20, 0, 0, 740, LV_TEXT_FLAG_NONE);
  const int h = head + size.y + 14;
  lv_obj_t *c = box_create(s_list, 0, *y, 776, h);
  card_style(c, false);
  lv_obj_t *l = label_create(c, &inter_20, theme(TH_SECONDARY));
  lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_width(l, 740);
  lv_label_set_text(l, text);
  lv_obj_set_pos(l, 14, head);
  *y += h + 8;
  return c;
}

static void update_read(const scan_result_t *r)
{
  char t[80];
  switch (r->data)
  {
  case SCAN_NONE: snprintf(t, sizeof(t), "%s", tr(s_lang, T_DATA_HINT)); break;
  case SCAN_WAIT: snprintf(t, sizeof(t), tr(s_lang, T_DATA_BUSY), r->group, r->groups); break;
  case SCAN_OK: snprintf(t, sizeof(t), tr(s_lang, T_DATA_DONE), r->groups); break;
  case SCAN_SKIPPED: snprintf(t, sizeof(t), "%s", tr(s_lang, T_DATA_MOVING)); break;
  case SCAN_SILENT: snprintf(t, sizeof(t), "%s", tr(s_lang, T_MODULE_SILENT)); break;
  case SCAN_ERROR: snprintf(t, sizeof(t), tr(s_lang, T_DATA_FAILED), r->groups); break;
  }
  label_put(s_read_text, t, &inter_20, 288, READ_Y + 43, LEFT);
  lv_obj_set_style_text_color(s_read_text, theme(r->data == SCAN_SKIPPED || r->data == SCAN_ERROR || r->data == SCAN_SILENT ? TH_WARN : TH_SECONDARY), 0);
  lv_obj_set_style_opa(s_read, r->busy ? LV_OPA_50 : LV_OPA_COVER, 0);
}

static void update_module(const scan_result_t *r)
{
  if (s_read != NULL)
  {
    update_read(r);
  }
  const scan_module_t *m = &r->m[s_module];
  const count_t c = count(m, s_module);
  const uint8_t addr = SCAN_ADDR[s_module];
  char t[96], num[8], pcode[8];
  int n = snprintf(t, sizeof(t), tr(s_lang, T_N_FAULTS), c.shown);
  n += snprintf(t + n, sizeof(t) - (size_t)n, " · 0x%02X", addr);
  if (c.hidden)
  {
    n += snprintf(t + n, sizeof(t) - (size_t)n, " · ");
    snprintf(t + n, sizeof(t) - (size_t)n, tr(s_lang, T_HIDDEN), c.hidden);
  }
  label_put(s_title, m->clear_failed ? tr(s_lang, T_CLEAR_FAILED) : t, &inter_20, 152, 72, LEFT);
  lv_obj_set_style_text_color(s_title, theme(m->clear_failed ? TH_CRIT : TH_SECONDARY), 0);
  lv_obj_set_hidden(s_button, r->reading || (!r->busy && m->n == 0));
  if (r->busy && !r->clearing)
  {
    snprintf(t, sizeof(t), "%d/%d", r->current + 1, SCAN_MODULES);
  }
  else
  {
    snprintf(t, sizeof(t), "%s", tr(s_lang, r->busy ? T_CLEARING : T_HOLD_CLEAR));
  }
  label_put(s_button_text, t, &inter_24, CLEAR_W / 2, 43, MIDDLE);

  lv_obj_clean(s_list);
  int y = 0;
  if (c.shown == 0)
  {
    static const text_id_t WHY[] = {[SCAN_NONE] = T_NOT_SCANNED, [SCAN_WAIT] = T_NOT_SCANNED, [SCAN_OK] = T_NO_FAULTS,
                                    [SCAN_SILENT] = T_MODULE_SILENT, [SCAN_ERROR] = T_MODULE_ERROR, [SCAN_SKIPPED] = T_ABS_REASON};
    card(&y, 14, tr(s_lang, WHY[m->state]));
    return;
  }
  for (int k = 0; k < m->n; k++)
  {
    dtc_text(&m->code[k], num, pcode);
    if (dtc_ignored(addr, num))
    {
      continue;
    }
    const char *text = dtc_description(s_lang, num);
    const lv_color_t color = theme(dtc_active(&m->code[k]) ? TH_CRIT : TH_WARN);
    lv_obj_t *o = card(&y, 54, text ? text : tr(s_lang, T_NO_DESCRIPTION));
    label_put(label_create(o, &inter_32, color), num, &inter_32, 16, 42, LEFT);
    label_put(label_create(o, &inter_24, theme(TH_TEXT)), pcode, &inter_24, 152, 42, LEFT);
    label_put(label_create(o, &inter_20, color), tr(s_lang, dtc_active(&m->code[k]) ? T_ACTIVE : T_STORED), &inter_20, 760, 42, RIGHT);
  }
}

void faults_update(const app_state_t *a)
{
  s_busy = a->scan.busy;
  const uint32_t now = fingerprint(&a->scan);
  if (s_drawn && now == s_seen)
  {
    return;
  }
  s_drawn = true;
  s_seen = now;
  lv_obj_set_style_opa(s_button, s_busy ? LV_OPA_50 : LV_OPA_COVER, 0);
  if (s_module < 0)
  {
    update_list(&a->scan);
  }
  else
  {
    update_module(&a->scan);
  }
}
