#include "picker.h"
#include "theme.h"
#include "widgets.h"

#include <stdio.h>

#define COLS 4
#define CELL_W 190
#define CELL_H PICKER_CELL_H
#define TOP 44

int picker_cells = PICKER_CELLS;
int picker_per_page(int items) { return items < picker_cells ? picker_cells - 1 : picker_cells - 2; }
int picker_pages(int items) { return items == 0 ? 1 : (items + picker_per_page(items) - 1) / picker_per_page(items); }

typedef struct { param_t p; lv_obj_t *value, *unit; } cell_t;
static cell_t s_cell[P_COUNT];
static int s_n;
static lang_t s_lang;
static void (*s_done)(param_t);

static void clicked(lv_event_t *e) { s_done((param_t)(intptr_t)lv_event_get_user_data(e)); }

lv_obj_t *picker_cell(lv_obj_t *parent, int i, bool on)
{
  return button_create(parent, 8 + (i % COLS) * (CELL_W + 8), TOP + (i / COLS) * (CELL_H + 8), CELL_W, CELL_H, on);
}

lv_obj_t *picker_name(lv_obj_t *cell, param_t p, lang_t l)
{
  const char *name = tr(l, PARAMS[p].label);
  const lv_font_t *f = text_width(name, &inter_24) <= CELL_W - 28 ? &inter_24 : &inter_20;
  lv_obj_t *o = label_create(cell, f, theme(TH_SECONDARY));
  label_put(o, name, f, 14, 34, LEFT);
  return o;
}

static void (*s_page_cb)(int);
static void page_clicked(lv_event_t *e) { s_page_cb((int)(intptr_t)lv_event_get_user_data(e)); }

static void text_cell(lv_obj_t *parent, int i, const char *text, lv_event_cb_t cb, int arg)
{
  lv_obj_t *b = picker_cell(parent, i, false);
  lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, (void *)(intptr_t)arg);
  label_put(label_create(b, &inter_24, theme(TH_TEXT)), text, &inter_24, CELL_W / 2, CELL_H / 2 + 9, MIDDLE);
}

void picker_last(lv_obj_t *parent, const char *text, lv_event_cb_t cb, int items, int page, void (*on_page)(int))
{
  const int pages = picker_pages(items);
  if (pages > 1)
  {
    char t[32];
    snprintf(t, sizeof(t), "%d/%d →", page + 1, pages);
    s_page_cb = on_page;
    text_cell(parent, picker_cells - 2, t, page_clicked, (page + 1) % pages);
  }
  text_cell(parent, picker_cells - 1, text, cb, P_COUNT);
}

void picker_create(lv_obj_t *parent, param_t current, bool numeric_only, const settings_t *s, int page, void (*done)(param_t), void (*on_page)(int))
{
  s_lang = s->lang;
  s_done = done;
  s_n = 0;
  label_put(label_create(parent, &inter_24, theme(TH_TEXT)), tr(s_lang, T_PICK), &inter_24, 16, 32, LEFT);
  param_t item[P_COUNT];
  int items = 0, at = 0;
  for (param_t p = 0; p < P_COUNT; p++)
  {
    // Wyłączony w ustawieniach zostaje na liście tylko wtedy, gdy to pole właśnie go pokazuje.
    if ((numeric_only && !param_numeric(p)) || (p != current && !settings_offered(s, p)))
    {
      continue;
    }
    at = p == current ? items : at;
    item[items++] = p;
  }
  const int per = picker_per_page(items);
  page = page < 0 ? at / per : page;
  for (int i = page * per; i < items && s_n < per; i++)
  {
    const param_t p = item[i];
    cell_t *c = &s_cell[s_n];
    lv_obj_t *b = picker_cell(parent, s_n, p == current);
    lv_obj_add_event_cb(b, clicked, LV_EVENT_CLICKED, (void *)(intptr_t)p);
    lv_obj_t *name = picker_name(b, p, s_lang);
    if (p == current)
    {
      lv_obj_set_style_text_color(name, theme(TH_ACCENT), 0);
    }
    c->p = p;
    c->value = label_create(b, &inter_44, theme(TH_TEXT));
    c->unit = label_create(b, &inter_20, theme(TH_SECONDARY));
    s_n++;
  }
  picker_last(parent, tr(s_lang, T_CLOSE), clicked, items, page, on_page);
}

void picker_update(const app_state_t *a)
{
  for (int i = 0; i < s_n; i++)
  {
    const cell_t *c = &s_cell[i];
    shown_t s;
    car_show(&a->car, c->p, s_lang, a->now, &s);
    const char *unit = s.valid ? tr(s_lang, PARAMS[c->p].unit) : "";
    const lv_font_t *f = font_fit(s.text, "", CELL_W - 28, &inter_44);
    const int w = text_width(s.text, f);
    const bool room = w + 8 + text_width(unit, &inter_20) <= CELL_W - 28;
    label_put(c->value, s.text, f, 14, CELL_H - 24, LEFT);
    label_put(c->unit, room ? unit : "", &inter_20, 14 + w + 8, CELL_H - 24, LEFT);
    const lv_color_t color = s.valid ? theme_zone(s.zone, TH_TEXT) : theme(TH_SECONDARY);
    if (!lv_color_eq(lv_obj_get_style_text_color(c->value, 0), color))
    {
      lv_obj_set_style_text_color(c->value, color, 0);
    }
  }
}
