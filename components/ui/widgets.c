#include "widgets.h"
#include "theme.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define BORDER 2
#define PAD 16
#define ARC_FROM 135
#define ARC_SPAN 270

static const lv_font_t *const FONTS[] = {&inter_250, &inter_104, &inter_92, &inter_76, &inter_44, &inter_32, &inter_24};
#define FONT_N (int)(sizeof(FONTS) / sizeof(FONTS[0]))

// Duże cyfry nieco ciaśniej, jak na makiecie.
static int spacing(const lv_font_t *f) { return f->line_height >= inter_76.line_height ? -2 : 0; }

int text_width(const char *t, const lv_font_t *f)
{
  lv_point_t p;
  lv_text_get_size(&p, t, f, spacing(f), 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
  return p.x;
}

// Wysokość cyfr i wielkich liter Inter to ok. 0,73 rozmiaru; łańcuch miar bez wczytywania glifów.
static int cap(const lv_font_t *f)
{
  static const uint8_t CAP[FONT_N] = {182, 76, 67, 55, 32, 23, 17};
  for (int i = 0; i < FONT_N; i++)
  {
    if (FONTS[i] == f)
    {
      return CAP[i];
    }
  }
  return 17;
}

const lv_font_t *font_fit(const char *text, const char *sample, int width, const lv_font_t *from)
{
  int i = 0;
  while (FONTS[i] != from)
  {
    i++;
  }
  for (; i < FONT_N - 1; i++)
  {
    if (FONTS[i] == &inter_250 && text[strspn(text, "0123456789PRNDSM")] != '\0')
    {
      continue;
    }
    if (text_width(text, FONTS[i]) <= width && text_width(sample, FONTS[i]) <= width)
    {
      break;
    }
  }
  return FONTS[i];
}

lv_obj_t *box_create(lv_obj_t *parent, int x, int y, int w, int h)
{
  lv_obj_t *o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_set_clickable(o, false);
  lv_obj_set_scrollable(o, false);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  return o;
}

lv_obj_t *label_create(lv_obj_t *parent, const lv_font_t *font, lv_color_t color)
{
  lv_obj_t *l = lv_label_create(parent);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_letter_space(l, spacing(font), 0);
  lv_obj_set_style_text_color(l, color, 0);
  lv_label_set_text(l, "");
  return l;
}

void label_put(lv_obj_t *l, const char *t, const lv_font_t *f, int x, int base, anchor_t a)
{
  const int w = text_width(t, f);
  const int b = lv_obj_get_style_border_width(lv_obj_get_parent(l), 0);
  if (strcmp(lv_label_get_text(l), t) != 0)
  {
    lv_label_set_text(l, t);
  }
  if (lv_obj_get_style_text_font(l, 0) != f)
  {
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_letter_space(l, spacing(f), 0);
  }
  lv_obj_set_pos(l, x - (a == MIDDLE ? w / 2 : a == RIGHT ? w : 0) - b, base - (f->line_height - f->base_line) - b);
  lv_obj_set_hidden(l, t[0] == '\0');
}

static void rect(lv_obj_t *o, lv_color_t c, int radius)
{
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(o, c, 0);
  lv_obj_set_style_radius(o, radius, 0);
}

void card_style(lv_obj_t *o, bool on)
{
  rect(o, theme(on ? TH_OK_BG : TH_PANEL), 14);
  lv_obj_set_style_border_width(o, BORDER, 0);
  lv_obj_set_style_border_color(o, theme(on ? TH_ACCENT : TH_BORDER), 0);
}

lv_obj_t *button_create(lv_obj_t *parent, int x, int y, int w, int h, bool on)
{
  // Położenie jak na rysunku, także wewnątrz karty z ramką.
  const int b = lv_obj_get_style_border_width(parent, 0);
  lv_obj_t *o = box_create(parent, x - b, y - b, w, h);
  card_style(o, on);
  lv_obj_set_clickable(o, true);
  return o;
}

static lv_obj_t *arc_create(lv_obj_t *parent, int cx, int cy, int radius, int width, lv_color_t c)
{
  lv_obj_t *a = lv_arc_create(parent);
  lv_obj_remove_style_all(a);
  lv_obj_set_clickable(a, false);
  lv_obj_set_pos(a, cx - radius, cy - radius);
  lv_obj_set_size(a, 2 * radius, 2 * radius);
  lv_arc_set_bg_angles(a, ARC_FROM, ARC_FROM + ARC_SPAN);
  lv_obj_set_style_arc_width(a, width, LV_PART_MAIN);
  lv_obj_set_style_arc_color(a, c, LV_PART_MAIN);
  lv_obj_set_style_arc_opa(a, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_arc_rounded(a, false, LV_PART_MAIN);
  return a;
}

static void clicked(lv_event_t *e)
{
  const widget_t *w = lv_event_get_user_data(e);
  w->on_tap(w->slot);
}

void widget_create(widget_t *w, widget_kind_t kind, lv_obj_t *parent, const lv_area_t *at, int slot, void (*on_tap)(int))
{
  memset(w, 0, sizeof(*w));
  w->kind = kind;
  w->w = lv_area_get_width(at);
  w->h = lv_area_get_height(at);
  w->slot = slot;
  w->on_tap = on_tap;
  w->box = box_create(parent, at->x1, at->y1, w->w, w->h);
  lv_obj_set_clickable(w->box, true);
  lv_obj_set_event_bubble(w->box, true);  // długie przytrzymanie obsługuje ekran (ui.c)
  lv_obj_add_event_cb(w->box, clicked, LV_EVENT_CLICKED, w);
  if (kind == W_TILE)
  {
    card_style(w->box, false);
    w->track = box_create(w->box, PAD - BORDER, w->h - 20 - BORDER, w->w - 2 * PAD, 8);
    rect(w->track, theme(TH_TRACK), 4);
    w->bar = box_create(w->track, 0, 0, 0, 8);
    rect(w->bar, theme(TH_ACCENT), 4);
  }
  else if (kind == W_STRIP)
  {
    for (int i = 0; i < STRIP_SEGMENTS; i++)
    {
      w->seg[i] = box_create(w->box, 10 + i * 224 / 10, 40, 18, 34);
      rect(w->seg[i], theme(TH_TRACK), 3);
    }
  }
  else if (kind == W_DIAL)
  {
    w->track = arc_create(w->box, 212, 236, 201, 30, theme(TH_TRACK));
    w->arc = w->track;
    lv_arc_set_range(w->arc, 0, 1000);
    lv_arc_set_value(w->arc, 0);
    lv_obj_set_style_arc_width(w->arc, 30, LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(w->arc, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(w->arc, false, LV_PART_INDICATOR);
    w->zone[0] = arc_create(w->box, 212, 236, 209, 6, theme(TH_WARN));
    w->zone[1] = arc_create(w->box, 212, 236, 209, 6, theme(TH_CRIT));
  }
  w->label = label_create(w->box, &inter_24, theme(TH_SECONDARY));
  w->value = label_create(w->box, &inter_32, theme(TH_TEXT));
  w->unit = label_create(w->box, &inter_24, theme(TH_SECONDARY));
  w->small = label_create(w->box, &inter_76, theme(TH_ACCENT));
}

static float frac_of(const param_def_t *d, float v) { return (v - d->min) / (d->max - d->min); }

static void zone_arc(lv_obj_t *a, float from, float to)
{
  const bool on = !isnan(from) && !isnan(to) && to > from;
  lv_obj_set_hidden(a, !on);
  if (on)
  {
    lv_arc_set_bg_angles(a, ARC_FROM + (int)(ARC_SPAN * from), ARC_FROM + (int)(ARC_SPAN * to));
  }
}

void widget_set(widget_t *w, param_t p, lang_t l)
{
  w->p = p;
  w->lang = l;
  w->drawn = false;
  if (w->kind == W_DIAL)
  {
    const param_def_t *d = &PARAMS[p];
    const limits_t lim = car_limits(p);
    const bool n = param_numeric(p);
    lv_obj_set_hidden(w->arc, !n);
    zone_arc(w->zone[0], n ? frac_of(d, lim.warn) : NAN, n && !isnan(lim.crit) ? frac_of(d, lim.crit) : 1);
    zone_arc(w->zone[1], n ? frac_of(d, lim.crit) : NAN, 1);
  }
}

// Najszerszy zwykły tekst wartości (cyfry mają stałą szerokość).
static void sample_text(const widget_t *w, char out[24])
{
  const param_def_t *d = &PARAMS[w->p];
  char lo[12];
  out[0] = '\0';
  if (param_numeric(w->p))
  {
    snprintf(out, 24, "%.*f", d->dec, (double)d->max);
    snprintf(lo, sizeof(lo), "%.*f", d->dec, (double)d->min);
    if (strlen(lo) > strlen(out))
    {
      strcpy(out, lo);
    }
  }
}

static void draw_tile(widget_t *w, const shown_t *s, const char *sample)
{
  const char *name = tr(w->lang, PARAMS[w->p].label), *unit = s->valid ? tr(w->lang, PARAMS[w->p].unit) : "";
  const int room = w->w - 2 * PAD, base = w->h - 40;
  const lv_font_t *f = font_fit(s->text, sample, room, w->h >= 200 ? &inter_104 : &inter_92);
  const lv_font_t *lf = text_width(name, &inter_24) <= room ? &inter_24 : &inter_20;
  label_put(w->label, name, lf, PAD, 36, LEFT);
  label_put(w->value, s->text, f, PAD - 2, base, LEFT);
  // Jednostka: za wartością, a gdy tam ciasno - obok nazwy albo pod nią. Miejsce nie zależy od bieżącej liczby.
  const int uw = text_width(unit, &inter_24), widest = LV_MAX(text_width(sample, f), text_width(s->text, f));
  if (widest + 10 + uw <= room)
  {
    label_put(w->unit, unit, &inter_24, PAD - 2 + text_width(s->text, f) + 10, base, LEFT);
  }
  else if (text_width(name, lf) + 10 + uw <= room)
  {
    label_put(w->unit, unit, &inter_24, w->w - PAD, 36, RIGHT);
  }
  else
  {
    label_put(w->unit, unit, &inter_24, PAD, 64, LEFT);
  }
  // Cały kafelek zmienia kolor na progu; LAUNCH „jeszcze nie" to nie alarm, wystarczy kolor tekstu.
  const bool alarm = param_numeric(w->p) && (s->zone == Z_WARN || s->zone == Z_CRIT), ok = s->zone == Z_OK;
  lv_obj_set_style_bg_color(w->box, theme(ok ? TH_OK_BG : !alarm ? TH_PANEL : s->zone == Z_WARN ? TH_WARN_BG : TH_CRIT_BG), 0);
  lv_obj_set_style_border_color(w->box, alarm || ok ? theme_zone(s->zone, TH_BORDER) : theme(TH_BORDER), 0);
  const lv_color_t side = alarm ? theme_zone(s->zone, TH_SECONDARY) : theme(TH_SECONDARY);
  lv_obj_set_style_text_color(w->label, side, 0);
  lv_obj_set_style_text_color(w->unit, side, 0);
  lv_obj_set_style_bg_color(w->bar, theme_zone(s->zone, TH_ACCENT), 0);
  lv_obj_set_hidden(w->track, !param_numeric(w->p));
}

static void draw_center(widget_t *w, const shown_t *s, const char *sample)
{
  const bool lever = w->p == P_LEVER;
  const char big[2] = {s->gear ? s->gear : s->lever, 0}, letter[2] = {s->gear ? s->lever : 0, 0};
  const char *text = lever && s->lever ? big : s->text;
  const lv_font_t *f = font_fit(text, sample, w->w - 2 * PAD, &inter_250);
  const int middle = w->w / 2, base = f == &inter_250 ? 216 : 125 + cap(f) / 2;
  label_put(w->value, text, f, letter[0] ? middle + 14 : middle, base, MIDDLE);
  label_put(w->small, letter, &inter_76, 8, 62, LEFT);
  label_put(w->label, lever ? "" : tr(w->lang, PARAMS[w->p].label), &inter_24, middle, 26, MIDDLE);
  label_put(w->unit, s->valid ? tr(w->lang, PARAMS[w->p].unit) : "", &inter_24, middle, f == &inter_250 ? 242 : base + 40, MIDDLE);
}

static void draw_plain(widget_t *w, const shown_t *s, const char *sample)
{
  const param_def_t *d = &PARAMS[w->p];
  char caption[48];
  if (w->p == P_SPEED)
  {
    snprintf(caption, sizeof(caption), "%s", tr(w->lang, d->unit));  // km/h mówi samo za siebie
  }
  else
  {
    snprintf(caption, sizeof(caption), "%s %s", tr(w->lang, d->label), tr(w->lang, d->unit));
    caption[strlen(caption) - (d->unit == T_EMPTY)] = '\0';
  }
  const lv_font_t *f = font_fit(s->text, sample, w->w - 2 * PAD, &inter_92);
  label_put(w->value, s->text, f, w->w / 2, 40 + cap(f) / 2, MIDDLE);
  label_put(w->unit, caption, &inter_24, w->w / 2, 108, MIDDLE);
}

static void draw_dial(widget_t *w, const shown_t *s, const char *sample)
{
  const bool n = param_numeric(w->p);
  const lv_font_t *f = font_fit(s->text, sample, n ? 290 : 400, &inter_104);
  label_put(w->value, s->text, f, 212, 224 + cap(f) / 2, MIDDLE);
  label_put(w->unit, s->valid ? tr(w->lang, PARAMS[w->p].unit) : "", &inter_24, 212, 306, MIDDLE);
  label_put(w->label, tr(w->lang, PARAMS[w->p].label), &inter_24, 212, 424, MIDDLE);
  lv_obj_set_style_arc_color(w->arc, theme_zone(s->zone, TH_ACCENT), LV_PART_INDICATOR);
}

static void draw_strip(widget_t *w, const shown_t *s)
{
  label_put(w->label, tr(w->lang, PARAMS[w->p].label), &inter_24, 18, 30, LEFT);
  label_put(w->value, s->text, &inter_32, 780, 31, RIGHT);
}

static lv_color_t segment_color(const widget_t *w, int i, bool on, zone_t zone)
{
  const param_def_t *d = &PARAMS[w->p];
  const float v = d->min + (d->max - d->min) * (float)(i + 1) / STRIP_SEGMENTS;
  const limits_t lim = car_limits(w->p);
  const lv_color_t c = theme(v > lim.crit ? TH_CRIT : v > lim.warn ? TH_WARN : zone == Z_COLD ? TH_COLD : TH_ACCENT);
  return on ? c : lv_color_mix(c, theme(TH_BG), 41);  // 16 %
}

static void set_level(widget_t *w, const shown_t *s, bool all)
{
  const float frac = isnan(s->frac) ? 0 : s->frac;
  if (w->kind == W_TILE)
  {
    const int level = (int)lroundf(frac * (float)(w->w - 2 * PAD));
    if (all || level != w->level)
    {
      lv_obj_set_width(w->bar, level);
      w->level = level;
    }
  }
  else if (w->kind == W_DIAL)
  {
    const int level = (int)lroundf(frac * 1000);
    if (all || level != w->level)
    {
      lv_arc_set_value(w->arc, level);
      w->level = level;
    }
  }
  else if (w->kind == W_STRIP)
  {
    const int level = (int)(frac * STRIP_SEGMENTS + 0.001f);
    for (int i = 0; i < STRIP_SEGMENTS; i++)
    {
      if (all || (i < level) != (i < w->level))
      {
        lv_obj_set_style_bg_color(w->seg[i], segment_color(w, i, i < level, s->zone), 0);
      }
    }
    w->level = level;
  }
}

void widget_update(widget_t *w, const shown_t *s)
{
  const shown_t *o = &w->shown;
  const bool all = !w->drawn || strcmp(s->text, o->text) != 0 || s->zone != o->zone || s->valid != o->valid ||
                   s->lever != o->lever || s->gear != o->gear;
  const bool recolor = !w->drawn || s->zone != o->zone;
  if (all)
  {
    char sample[24];
    sample_text(w, sample);
    switch (w->kind)
    {
    case W_TILE: draw_tile(w, s, sample); break;
    case W_CENTER: draw_center(w, s, sample); break;
    case W_PLAIN: draw_plain(w, s, sample); break;
    case W_DIAL: draw_dial(w, s, sample); break;
    case W_STRIP: draw_strip(w, s); break;
    }
    lv_obj_set_style_text_color(w->value, s->valid ? theme_zone(s->zone, TH_TEXT) : theme(TH_SECONDARY), 0);
  }
  set_level(w, s, recolor);
  w->shown = *s;
  w->drawn = true;
}
