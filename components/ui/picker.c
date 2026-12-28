#include "picker.h"
#include "theme.h"
#include "widgets.h"

#define COLS 4
#define CELL_W 190
#define CELL_H 134
#define TOP 44

typedef struct { param_t p; lv_obj_t *value, *unit; } cell_t;
static cell_t s_cell[P_COUNT];
static int s_n;
static lang_t s_lang;
static void (*s_done)(param_t);

static void clicked(lv_event_t *e) { s_done((param_t)(intptr_t)lv_event_get_user_data(e)); }

static lv_obj_t *cell(lv_obj_t *parent, int i, param_t p, bool on)
{
  lv_obj_t *b = button_create(parent, 8 + (i % COLS) * (CELL_W + 8), TOP + (i / COLS) * (CELL_H + 8), CELL_W, CELL_H, on);
  lv_obj_add_event_cb(b, clicked, LV_EVENT_CLICKED, (void *)(intptr_t)p);
  return b;
}

void picker_create(lv_obj_t *parent, param_t current, bool numeric_only, lang_t l, void (*done)(param_t))
{
  s_lang = l;
  s_done = done;
  s_n = 0;
  label_put(label_create(parent, &inter_24, theme(TH_TEXT)), tr(l, T_PICK), &inter_24, 16, 32, LEFT);
  for (param_t p = 0; p < P_COUNT; p++)
  {
    if (numeric_only && !param_numeric(p))
    {
      continue;
    }
    cell_t *c = &s_cell[s_n];
    lv_obj_t *b = cell(parent, s_n, p, p == current);
    const char *name = tr(l, PARAMS[p].label);
    const lv_font_t *f = text_width(name, &inter_24) <= CELL_W - 28 ? &inter_24 : &inter_20;
    label_put(label_create(b, f, theme(p == current ? TH_ACCENT : TH_SECONDARY)), name, f, 14, 34, LEFT);
    c->p = p;
    c->value = label_create(b, &inter_44, theme(TH_TEXT));
    c->unit = label_create(b, &inter_20, theme(TH_SECONDARY));
    s_n++;
  }
  lv_obj_t *b = cell(parent, COLS * 3 - 1, P_COUNT, false);
  label_put(label_create(b, &inter_24, theme(TH_TEXT)), tr(l, T_CLOSE), &inter_24, CELL_W / 2, CELL_H / 2 + 9, MIDDLE);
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
