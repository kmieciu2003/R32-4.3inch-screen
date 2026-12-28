#include "chart.h"
#include "pages.h"
#include "theme.h"
#include "widgets.h"

#include <math.h>
#include <stdio.h>

#define TILE_W 320
#define TILE_H 100
#define TILE_Y 372
#define TILE_PAD 14
#define VALUE_BASE 77
#define ZOOM_W 60
#define ZOOM_X 336  // −, a obok +
#define NAME_W 130
#define GRID 5
#define LINE 3

typedef struct { param_t p; lv_color_t color; const lv_font_t *font; int right; lv_obj_t *value; } side_t;
static side_t s_side[SLOTS_CHART];
static const history_t *s_h;
static void (*s_tap)(int);
static lang_t s_lang;
static lv_obj_t *s_plot, *s_ago[2], *s_zoom[2];
int chart_zoom;

static void clicked(lv_event_t *e) { s_tap((int)(intptr_t)lv_event_get_user_data(e)); }

static int y_of(param_t p, float v)
{
  const param_def_t *d = &PARAMS[p];
  const float f = fminf(fmaxf((v - d->chart_min) / (d->chart_max - d->chart_min), 0), 1);
  return (int)lroundf((PLOT_H - 1) * (1 - f));
}

static bool on_scale(param_t p, float v) { return v > PARAMS[p].chart_min && v < PARAMS[p].chart_max; }  // NAN: fałsz

// ---------------------------------------------------------------- rysowanie
static void segment(lv_layer_t *layer, lv_draw_line_dsc_t *d, int x1, int y1, int x2, int y2)
{
  d->p1.x = x1;
  d->p1.y = y1;
  d->p2.x = x2;
  d->p2.y = y2;
  lv_draw_line(layer, d);
}

// Lewa seria kreski, prawa kropki.
static void threshold_dsc(lv_draw_line_dsc_t *d, int side, theme_id_t color)
{
  lv_draw_line_dsc_init(d);
  d->color = theme(color);
  d->width = side == 0 ? 2 : 3;
  d->dash_width = side == 0 ? 10 : 3;
  d->dash_gap = side == 0 ? 6 : 5;
}

// Krzywa to pionowe słupki, po jednym na kolumnę pikseli; równe sąsiednie łączą się w jeden. Ukośne odcinki
// LVGL trwały na płytce 200 ms, a całość rysuje się co sekundę.
typedef struct { int x1, x2, top, bottom; } bar_t;

static void bar_draw(lv_layer_t *layer, lv_draw_fill_dsc_t *d, const bar_t *b)
{
  const lv_area_t a = {b->x1 - LINE / 2, b->top - LINE / 2, b->x2 + LINE / 2, b->bottom + LINE / 2};
  lv_draw_fill(layer, d, &a);
}

static void bar_add(lv_layer_t *layer, lv_draw_fill_dsc_t *d, bar_t *run, bar_t next)
{
  if (run->x1 >= 0 && run->top == next.top && run->bottom == next.bottom && next.x1 == run->x2 + 1)
  {
    run->x2 = next.x2;
    return;
  }
  if (run->x1 >= 0)
  {
    bar_draw(layer, d, run);
  }
  *run = next;
}

static void series(lv_layer_t *layer, const side_t *s, int x0, int y0)
{
  lv_draw_fill_dsc_t d;
  lv_draw_fill_dsc_init(&d);
  d.color = s->color;
  bar_t run = {.x1 = -1}, col = {.x1 = -1};  // x1 < 0: pusty
  int last = 0;
  const int n = ZOOM[chart_zoom].n;
  for (int i = 0; i < n; i++)
  {
    const float v = history_at(s_h, s->p, chart_zoom, i);
    if (isnan(v))
    {
      if (col.x1 >= 0)
      {
        bar_add(layer, &d, &run, col);
      }
      col.x1 = -1;
      continue;
    }
    const int x = x0 + i * (PLOT_W - 1) / (n - 1), y = y0 + y_of(s->p, v);
    if (col.x1 >= 0 && x != col.x1)
    {
      const int from = col.x1, y_from = last;
      for (int k = from + 1; k <= x; k++)  // po zbliżeniu próbki są co kilka kolumn
      {
        const int to = y_from + (y - y_from) * (k - from) / (x - from);
        const int mid = (last + to) / 2;  // sąsiednie kolumny spotykają się w połowie skoku
        col.top = LV_MIN(col.top, mid);
        col.bottom = LV_MAX(col.bottom, mid);
        bar_add(layer, &d, &run, col);
        col = (bar_t){k, k, LV_MIN(mid, to), LV_MAX(mid, to)};
        last = to;
      }
    }
    else if (col.x1 < 0)
    {
      col = (bar_t){x, x, y, y};
    }
    col.top = LV_MIN(col.top, y);
    col.bottom = LV_MAX(col.bottom, y);
    last = y;
  }
  if (col.x1 >= 0)
  {
    bar_add(layer, &d, &run, col);
  }
  if (run.x1 >= 0)
  {
    bar_draw(layer, &d, &run);
  }
}

static void draw(lv_event_t *e)
{
  lv_layer_t *layer = lv_event_get_layer(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  const int x0 = a.x1 + LINE, y0 = a.y1 + LINE, x1 = x0 + PLOT_W - 1;
  lv_draw_line_dsc_t d;
  lv_draw_line_dsc_init(&d);
  d.color = theme(TH_TRACK);
  d.width = 1;
  for (int i = 0; i < GRID; i++)
  {
    const int y = y0 + i * (PLOT_H - 1) / (GRID - 1);
    segment(layer, &d, x0, y, x1, y);
  }
  for (int i = 0; i < SLOTS_CHART; i++)
  {
    const limits_t lim = car_limits(s_side[i].p);
    const struct { float v; theme_id_t color; } T[] = {{lim.warn, TH_WARN}, {lim.cold, TH_SECONDARY}};
    for (int k = 0; k < 2; k++)
    {
      if (on_scale(s_side[i].p, T[k].v))
      {
        const int y = y0 + y_of(s_side[i].p, T[k].v);
        threshold_dsc(&d, i, T[k].color);
        segment(layer, &d, x0, y, x1, y);
      }
    }
  }
  for (int i = SLOTS_CHART - 1; i >= 0; i--)
  {
    series(layer, &s_side[i], x0, y0);
  }
}

static void draw_sample(lv_event_t *e)
{
  const int arg = (int)(intptr_t)lv_event_get_user_data(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  lv_draw_line_dsc_t d;
  threshold_dsc(&d, arg / 2, arg % 2 ? TH_SECONDARY : TH_WARN);
  const int len = d.dash_width, step = d.dash_width + d.dash_gap;
  d.dash_width = d.dash_gap = 0;  // LVGL liczy kreski od brzegu ekranu, więc pierwsza byłaby ucięta
  for (int x = a.x1; x + len - 1 <= a.x2; x += step)
  {
    segment(lv_event_get_layer(e), &d, x, a.y1 + 2, x + len, a.y1 + 2);
  }
}

// ---------------------------------------------------------------- budowa
static int threshold_row(lv_obj_t *tile, int side, bool lower, float v, int base)
{
  char t[24];
  snprintf(t, sizeof(t), "%s %g", lower ? "min" : "max", (double)v);
  lv_obj_t *o = box_create(tile, TILE_PAD - 2, base - 10, 28, 5);
  lv_obj_add_event_cb(o, draw_sample, LV_EVENT_DRAW_MAIN, (void *)(intptr_t)(side * 2 + lower));
  label_put(label_create(tile, &inter_20, theme(lower ? TH_SECONDARY : TH_WARN)), t, &inter_20, TILE_PAD + 36, base, LEFT);
  return 36 + text_width(t, &inter_20);
}

static void side_create(lv_obj_t *parent, int i, param_t p)
{
  side_t *s = &s_side[i];
  const param_def_t *d = &PARAMS[p];
  const limits_t lim = car_limits(p);
  s->p = p;
  s->color = theme(i == 0 ? TH_ACCENT : TH_SERIES2);
  lv_obj_t *tile = button_create(parent, i == 0 ? 8 : 800 - 8 - TILE_W, TILE_Y, TILE_W, TILE_H, false);
  lv_obj_set_event_bubble(tile, true);  // długie przytrzymanie obsługuje ekran (ui.c)
  lv_obj_add_event_cb(tile, clicked, LV_EVENT_CLICKED, (void *)(intptr_t)i);
  const char *name = tr(s_lang, d->label);
  const lv_font_t *f = text_width(name, &inter_24) <= NAME_W ? &inter_24 : &inter_20;
  label_put(label_create(tile, f, theme(TH_LABEL)), name, f, TILE_PAD, 33, LEFT);
  int base = 61, left = text_width(name, f);
  if (on_scale(p, lim.warn))
  {
    const int row = threshold_row(tile, i, false, lim.warn, base);
    left = LV_MAX(left, row);
    base += 26;
  }
  if (on_scale(p, lim.cold))
  {
    const int row = threshold_row(tile, i, true, lim.cold, base);
    left = LV_MAX(left, row);
    base += 26;
  }
  char low[24], high[24];
  snprintf(low, sizeof(low), "%.*f", d->dec, (double)d->min);
  snprintf(high, sizeof(high), "%.*f", d->dec, (double)d->max);
  // Jednostka za liczbą, a gdy zabrakłoby miejsca na duże cyfry (obroty), pod progiem. Wielkość liczby jest
  // stała w całym zakresie, także przy 99 -> 100.
  const char *unit = tr(s_lang, d->unit);
  const int unit_w = text_width(unit, &inter_24);
  const bool by_name = base >= TILE_H;  // pod dwoma progami nie ma już miejsca, więc jednostka stoi za nazwą
  const int unit_x = by_name ? TILE_PAD + text_width(name, f) + 8 : TILE_PAD;
  left = LV_MAX(left, by_name ? unit_x - TILE_PAD + unit_w : unit_w);
  const int room = TILE_W - 2 * TILE_PAD - left - 12;
  s->font = font_fit(low, high, room - unit_w - 8, &inter_76);
  const bool below = s->font != &inter_76;
  s->right = TILE_W - TILE_PAD - (below ? 0 : unit_w + 8);
  if (below)
  {
    s->font = font_fit(low, high, room, &inter_76);
  }
  label_put(label_create(tile, &inter_24, theme(TH_SECONDARY)), unit, &inter_24, below ? unit_x : TILE_W - TILE_PAD - unit_w,
            !below ? VALUE_BASE : by_name ? 33 : base, LEFT);
  s->value = label_create(tile, &inter_76, s->color);
  for (int k = 0; k < GRID; k++)
  {
    char t[24];
    snprintf(t, sizeof(t), "%g", (double)(d->chart_max - (d->chart_max - d->chart_min) * k / (GRID - 1)));
    label_put(label_create(parent, &inter_20, s->color), t, &inter_20, i == 0 ? PLOT_X - 8 : PLOT_X + PLOT_W + 8,
              PLOT_Y + k * (PLOT_H - 1) / (GRID - 1) + 7, i == 0 ? RIGHT : LEFT);
  }
}

static void ago(lv_obj_t *l, int seconds, int x, anchor_t a)
{
  char t[16];
  snprintf(t, sizeof(t), seconds >= 60 ? "-%d min" : "-%d s", seconds >= 60 ? seconds / 60 : seconds);
  label_put(l, t, &inter_20, x, PLOT_Y + PLOT_H + 22, a);
}

static void show_zoom(void)
{
  ago(s_ago[0], ZOOM[chart_zoom].seconds, PLOT_X, LEFT);
  ago(s_ago[1], ZOOM[chart_zoom].seconds / 2, PLOT_X + PLOT_W / 2, MIDDLE);
  for (int i = 0; i < 2; i++)
  {
    const bool end = chart_zoom == (i == 0 ? 0 : ZOOMS - 1);
    lv_obj_set_style_text_color(s_zoom[i], theme(end ? TH_BORDER : TH_TEXT), 0);
  }
}

static void on_zoom(lv_event_t *e)
{
  const int to = chart_zoom + (int)(intptr_t)lv_event_get_user_data(e);
  if (to >= 0 && to < ZOOMS)
  {
    chart_zoom = to;
    show_zoom();
    lv_obj_invalidate(s_plot);
  }
}

void chart_create(lv_obj_t *parent, const settings_t *s, const history_t *h, void (*on_tap)(int slot))
{
  s_h = h;
  s_tap = on_tap;
  s_lang = s->lang;
  for (int i = 0; i < SLOTS_CHART; i++)
  {
    side_create(parent, i, s->chart[i]);
  }
  label_put(label_create(parent, &inter_20, theme(TH_SECONDARY)), tr(s_lang, T_NOW), &inter_20, PLOT_X + PLOT_W, PLOT_Y + PLOT_H + 22, RIGHT);
  for (int i = 0; i < 2; i++)
  {
    s_ago[i] = label_create(parent, &inter_20, theme(TH_SECONDARY));
    lv_obj_t *b = button_create(parent, ZOOM_X + i * (ZOOM_W + 8), TILE_Y, ZOOM_W, TILE_H, false);
    lv_obj_set_event_bubble(b, true);  // jak kafelki
    lv_obj_add_event_cb(b, on_zoom, LV_EVENT_CLICKED, (void *)(intptr_t)(i == 0 ? -1 : 1));
    s_zoom[i] = label_create(b, &inter_32, theme(TH_TEXT));
    label_put(s_zoom[i], i == 0 ? "-" : "+", &inter_32, ZOOM_W / 2, TILE_H / 2 + 11, MIDDLE);
  }
  show_zoom();
  s_plot = box_create(parent, PLOT_X - LINE, PLOT_Y - LINE, PLOT_W + 2 * LINE, PLOT_H + 2 * LINE);  // zapas na grubość linii
  lv_obj_add_event_cb(s_plot, draw, LV_EVENT_DRAW_MAIN, NULL);
}

void chart_update(const app_state_t *a, int added)
{
  for (int i = 0; i < SLOTS_CHART; i++)
  {
    const side_t *s = &s_side[i];
    shown_t shown;
    car_show(&a->car, s->p, s_lang, a->now, &shown);
    label_put(s->value, shown.text, s->font, s->right, VALUE_BASE, RIGHT);
  }
  // Gęste próbki co drugą: pełne przerysowanie trwa ok. 50 ms.
  if (ZOOM[chart_zoom].fast ? (added & HISTORY_FAST) && s_h->fast.pos % 2 == 0 : (added & HISTORY_SLOW) != 0)
  {
    lv_obj_invalidate(s_plot);
  }
}
