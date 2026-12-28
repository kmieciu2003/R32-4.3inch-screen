#pragma once
#include "car.h"
#include "lvgl.h"

// Pole z jedną wartością. Każdy rodzaj pokazuje dowolny parametr (listwa tylko liczbowe).
typedef enum { W_TILE, W_STRIP, W_CENTER, W_PLAIN, W_DIAL } widget_kind_t;
#define STRIP_SEGMENTS 35

typedef struct {
  widget_kind_t kind;
  int w, h;
  param_t p;
  lang_t lang;
  lv_obj_t *box, *label, *value, *unit, *small;  // small: litera dźwigni obok dużego biegu
  lv_obj_t *bar, *track, *arc, *zone[2];
  lv_obj_t *seg[STRIP_SEGMENTS];
  shown_t shown;
  int level;  // pasek w pikselach, łuk w promilach, listwa w segmentach
  bool drawn;
  void (*on_tap)(int slot);
  int slot;
} widget_t;

// w musi istnieć tak długo jak obiekty LVGL
void widget_create(widget_t *w, widget_kind_t kind, lv_obj_t *parent, const lv_area_t *at, int slot, void (*on_tap)(int));
void widget_set(widget_t *w, param_t p, lang_t l);
void widget_update(widget_t *w, const shown_t *s);  // rusza tylko to, co się zmieniło

lv_obj_t *box_create(lv_obj_t *parent, int x, int y, int w, int h);  // goły prostokąt, bez klikania
lv_obj_t *label_create(lv_obj_t *parent, const lv_font_t *font, lv_color_t color);
int text_width(const char *t, const lv_font_t *f);

// Karta z ramką; on: wybrana. Przycisk to karta, którą można dotknąć.
void card_style(lv_obj_t *o, bool on);
lv_obj_t *button_create(lv_obj_t *parent, int x, int y, int w, int h, bool on);

// Tekst z linią pisma na wysokości base, we współrzędnych rodzica z ramką włącznie. Pusty tekst ukrywa napis.
typedef enum { LEFT, MIDDLE, RIGHT } anchor_t;
void label_put(lv_obj_t *l, const char *t, const lv_font_t *f, int x, int base, anchor_t a);

// Największa czcionka nie większa niż from, w której mieszczą się oba teksty (sample: najdłuższa spodziewana
// wartość, żeby liczba nie zmieniała wielkości przy 99 -> 100).
const lv_font_t *font_fit(const char *text, const char *sample, int width, const lv_font_t *from);
