#include "pages.h"
#include "theme.h"
#include "widgets.h"

typedef struct { widget_kind_t kind; int16_t x, y, w, h; } place_t;

// Położenia z docs/mockups/ekran-glowny.html
static const place_t BIG[SLOTS_BIG] = {
    {W_STRIP, 0, 0, 800, 80},     {W_CENTER, 264, 84, 272, 250}, {W_PLAIN, 264, 334, 272, 138}, {W_TILE, 8, 84, 250, 190},
    {W_TILE, 8, 282, 250, 190},   {W_TILE, 542, 84, 250, 190},   {W_TILE, 542, 282, 250, 190},
};
static const place_t DIAL[SLOTS_DIAL] = {
    {W_DIAL, 0, 0, 426, 480}, {W_TILE, 434, 8, 175, 228}, {W_TILE, 617, 8, 175, 228}, {W_TILE, 434, 244, 175, 228}, {W_TILE, 617, 244, 175, 228},
};
static const place_t GRID[SLOTS_GRID] = {
    {W_TILE, 8, 8, 256, 228},   {W_TILE, 272, 8, 256, 228},   {W_TILE, 536, 8, 256, 228},
    {W_TILE, 8, 244, 256, 228}, {W_TILE, 272, 244, 256, 228}, {W_TILE, 536, 244, 256, 228},
};
static const place_t *const PLACES[PAGE_FAULTS] = {BIG, DIAL, GRID};

static widget_t s_widgets[SLOTS_BIG];
static int s_n;
static lang_t s_lang;

uint8_t *page_params(settings_t *s, int page, int *n)
{
  static const uint8_t N[PAGE_FAULTS] = {SLOTS_BIG, SLOTS_DIAL, SLOTS_GRID};
  *n = page < PAGE_FAULTS ? N[page] : 0;
  return page == 0 ? s->big : page == 1 ? s->dial : page == 2 ? s->grid : NULL;
}

void pages_create(lv_obj_t *parent, int page, const settings_t *s, void (*on_tap)(int slot))
{
  const uint8_t *params = page_params((settings_t *)s, page, &s_n);
  s_lang = s->lang;
  for (int i = 0; i < s_n; i++)
  {
    const place_t *p = &PLACES[page][i];
    const lv_area_t at = {p->x, p->y, p->x + p->w - 1, p->y + p->h - 1};
    widget_create(&s_widgets[i], p->kind, parent, &at, i, on_tap);
    widget_set(&s_widgets[i], params[i], s_lang);
  }
  if (page == PAGE_FAULTS)
  {
    lv_obj_t *l = label_create(parent, &inter_24, theme(TH_SECONDARY));
    lv_label_set_text(l, tr(s_lang, T_FAULTS));
    lv_obj_set_pos(l, 16, 16);
  }
}

void pages_update(const app_state_t *a)
{
  for (int i = 0; i < s_n; i++)
  {
    shown_t shown;
    car_show(&a->car, s_widgets[i].p, s_lang, a->now, &shown);
    widget_update(&s_widgets[i], &shown);
  }
}

int pages_slots(void) { return s_n; }

uint32_t pages_fields(void)
{
  uint32_t f = 0;
  for (int i = 0; i < s_n; i++)
  {
    f |= param_fields(s_widgets[i].p);
  }
  return f;
}
