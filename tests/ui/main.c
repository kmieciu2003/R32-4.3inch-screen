#include "app.h"
#include "check.h"
#include "lvgl.h"
#include "pages.h"
#include "settings.h"
#include "sim.h"
#include "theme.h"
#include "ui.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

// ---------------------------------------------------------------- program pod ekranem
static app_state_t s_app;
static uint32_t s_want;
void app_read(app_state_t *out) { *out = s_app; }
void app_want(uint32_t fields) { s_want = fields; }
bool app_scan(void) { return true; }
bool app_clear(int module) { (void)module; return true; }

// ---------------------------------------------------------------- ekran i palec
#define W 800
#define H 480
static uint16_t s_fb[W * H];
static uint32_t s_ms;
static bool s_down;
static lv_point_t s_at;
static const char *s_dir;
static uint32_t clock_ms(void) { return s_ms; }
static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *p) { (void)a; (void)p; lv_display_flush_ready(d); }
static void finger(lv_indev_t *i, lv_indev_data_t *d)
{
  (void)i;
  d->point = s_at;
  d->state = s_down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}
static void run(uint32_t ms)
{
  for (uint32_t i = 0; i < ms; i += 5)
  {
    s_ms += 5;
    if (s_ms % 50 == 0) ui_tick();
    lv_timer_handler();
  }
}
static void press(int x, int y, uint32_t ms) { s_at = (lv_point_t){x, y}; s_down = true; run(ms); s_down = false; run(100); }
static void swipe(int dx)
{
  s_at = (lv_point_t){400 - dx / 2, 240};
  s_down = true;
  run(40);
  for (int i = 0; i < 10; i++) { s_at.x += dx / 10; run(20); }
  s_down = false;
  run(200);
}
static void save(const char *name)
{
  char path[200];
  lv_obj_invalidate(lv_screen_active());
  lv_refr_now(NULL);
  snprintf(path, sizeof(path), "%s/%s.ppm", s_dir, name);
  FILE *f = fopen(path, "wb");
  if (!f) { CHECK(!"zapis obrazu"); return; }
  fprintf(f, "P6 %d %d 255\n", W, H);
  for (int i = 0; i < W * H; i++)
  {
    const uint16_t c = s_fb[i];
    const uint8_t rgb[3] = {(uint8_t)((c >> 11) * 255 / 31), (uint8_t)(((c >> 5) & 63) * 255 / 63), (uint8_t)((c & 31) * 255 / 31)};
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
}

// ---------------------------------------------------------------- pomoc
static settings_t s_set;
static int s_saves, s_tapped;
static lv_obj_t *s_box;
static void changed(const settings_t *s) { (void)s; s_saves++; }
static void on_tap(int slot) { s_tapped = slot; }

static void open_page(int page)
{
  if (s_box) lv_obj_delete(s_box);
  s_box = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(s_box);
  lv_obj_set_size(s_box, W, H);
  lv_obj_set_style_bg_opa(s_box, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(s_box, theme(TH_BG), 0);
  pages_create(s_box, page, &s_set, on_tap);
  pages_update(&s_app);
  lv_obj_update_layout(s_box);
}
static void close_page(void) { if (s_box) lv_obj_delete(s_box); s_box = NULL; }

// Prostokąt, w którym naprawdę jest tusz liter.
static bool ink(lv_obj_t *l, lv_area_t *out)
{
  const lv_font_t *f = lv_obj_get_style_text_font(l, 0);
  const int gap = lv_obj_get_style_text_letter_space(l, 0);
  lv_area_t a;
  lv_obj_get_coords(l, &a);
  int x = a.x1;
  const int base = a.y1 + f->line_height - f->base_line;
  bool any = false;
  const char *t = lv_label_get_text(l);
  for (uint32_t i = 0; t[i];)
  {
    uint32_t c = (uint8_t)t[i++];
    if (c >= 0xC0) { int n = c >= 0xE0 ? 2 : 1; c &= n == 2 ? 0x0F : 0x1F; while (n--) c = c << 6 | (t[i++] & 0x3F); }
    lv_font_glyph_dsc_t g;
    if (!lv_font_get_glyph_dsc(f, &g, c, 0) || g.is_placeholder) { printf("     brak znaku U+%04X w „%s\"\n", (unsigned)c, t); CHECK(!"znak w foncie"); return false; }
    if (g.box_w)
    {
      const lv_area_t b = {x + g.ofs_x, base - g.ofs_y - g.box_h, x + g.ofs_x + g.box_w - 1, base - g.ofs_y - 1};
      if (!any) *out = b;
      else { out->x1 = LV_MIN(out->x1, b.x1); out->y1 = LV_MIN(out->y1, b.y1); out->x2 = LV_MAX(out->x2, b.x2); out->y2 = LV_MAX(out->y2, b.y2); }
      any = true;
    }
    x += g.adv_w + gap;
  }
  return any;
}
static bool inside(const lv_area_t *a, const lv_area_t *b) { return a->x1 >= b->x1 && a->y1 >= b->y1 && a->x2 <= b->x2 && a->y2 <= b->y2; }
static bool overlap(const lv_area_t *a, const lv_area_t *b) { return a->x1 <= b->x2 && b->x1 <= a->x2 && a->y1 <= b->y2 && b->y1 <= a->y2; }

static const char *s_what = "";
static void check_labels(lv_obj_t *o)
{
  lv_area_t seen[64], box;
  int n = 0;
  lv_obj_get_coords(o, &box);
  for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++)
  {
    lv_obj_t *c = lv_obj_get_child(o, i);
    if (lv_obj_is_hidden(c)) continue;
    if (!lv_obj_check_type(c, &lv_label_class)) { check_labels(c); continue; }
    lv_area_t a;
    if (!ink(c, &a)) continue;
    bool ok = inside(&a, &box);
    for (int k = 0; k < n; k++) ok = ok && !overlap(&a, &seen[k]);
    if (!ok) { printf("     %s: „%s\" (%d,%d-%d,%d) w polu (%d,%d-%d,%d)\n", s_what, lv_label_get_text(c), (int)a.x1, (int)a.y1, (int)a.x2, (int)a.y2, (int)box.x1, (int)box.y1, (int)box.x2, (int)box.y2); }
    CHECK(ok);
    if (n < 64) seen[n++] = a;
  }
}

static void put(r32_field_t f, float v) { car_set(&s_app.car, f, v, s_app.now); }
static void good_launch(void)
{
  put(F_LEVER, LEVER_S); put(F_SPEED, 0); put(F_BRAKE, 3); put(F_COOLANT, 90); put(F_OIL, 90); put(F_DSG, 90);
}

// ---------------------------------------------------------------- testy
// Każdy parametr w każdym polu, na każdej stronie, w obu językach.
static void no_label_leaves_its_box(void)
{
  enum { NORMAL, NOTHING, LOW, HIGH, COLD_ALL, STATES };
  static const r32_field_t LAUNCH[] = {F_LEVER, F_SPEED, F_BRAKE, F_COOLANT, F_OIL, F_DSG};
  const int cases = STATES + 6 + 9;
  for (int k = 0; k < cases; k++)
  {
    sim_state(&s_app, 0);
    if (k == NOTHING) memset(&s_app.car, 0, sizeof(s_app.car));
    if (k == LOW) for (int f = 0; f < F_COUNT; f++) if (f != F_LEVER && f != F_GEAR) put(f, -10);
    if (k == HIGH) { put(F_RPM, 7000); put(F_SPEED, 260); put(F_LOAD, 100); put(F_OIL, 150); put(F_DSG, 150); put(F_COOLANT, 130); put(F_VOLT, 15.9f); put(F_INTAKE, 80); put(F_OUTSIDE, 50); put(F_LEVER, LEVER_M); put(F_GEAR, 6); }
    if (k == COLD_ALL) { put(F_LEVER, LEVER_P); put(F_GEAR, 0); put(F_OIL, 20); put(F_DSG, 20); put(F_COOLANT, 20); }
    if (k >= STATES)
    {
      good_launch();
      const int m = k - STATES;
      if (m < 6) s_app.car.has[LAUNCH[m]] = false;  // „... ?"
      else if (m == 6) put(F_LEVER, LEVER_D);
      else if (m == 7) put(F_SPEED, 30);
      else if (m == 8) put(F_BRAKE, 0);
      else if (m < 12) put(LAUNCH[m - 6], 20);
      else if (m < 14) put(LAUNCH[m - 8 - 1], 140);
    }
    for (int lang = 0; lang < LANG_COUNT; lang++)
      for (int page = 0; page < 3; page++)
        for (int p = 0; p < P_COUNT; p++)
        {
          char what[80];
          snprintf(what, sizeof(what), "stan %d, język %d, strona %d, parametr %d", k, lang, page, p);
          s_what = what;
          s_set = SETTINGS_DEFAULT;
          s_set.lang = (uint8_t)lang;
          memset(s_set.big, p, SLOTS_BIG); memset(s_set.dial, p, SLOTS_DIAL); memset(s_set.grid, p, SLOTS_GRID);
          if (!param_numeric(p)) s_set.big[0] = P_RPM;
          open_page(page);
          check_labels(s_box);
        }
  }
  close_page();
}

static void every_indicator_is_tappable(void)
{
  static const int N[3] = {SLOTS_BIG, SLOTS_DIAL, SLOTS_GRID};
  static const lv_point_t AT[3][7] = {
      {{400, 40}, {400, 200}, {400, 400}, {133, 179}, {133, 377}, {667, 179}, {667, 377}},
      {{212, 236}, {521, 122}, {704, 122}, {521, 358}, {704, 358}},
      {{136, 122}, {400, 122}, {664, 122}, {136, 358}, {400, 358}, {664, 358}},
  };
  s_set = SETTINGS_DEFAULT;
  sim_state(&s_app, 0);
  for (int page = 0; page < 3; page++)
  {
    open_page(page);
    CHECK(pages_slots() == N[page]);
    for (int i = 0; i < N[page]; i++)
    {
      s_tapped = -1;
      press(AT[page][i].x, AT[page][i].y, 60);
      CHECK(s_tapped == i);
    }
  }
  close_page();
}

static uint32_t fields(const uint8_t *p, int n) { uint32_t f = 0; while (n--) f |= param_fields(p[n]); return f; }
static void fresh(void) { close_page(); s_set = SETTINGS_DEFAULT; s_saves = 0; sim_state(&s_app, 0); lv_obj_clean(lv_screen_active()); ui_create(&s_set, changed); run(100); }

static void swipe_wraps_around(void)
{
  fresh();
  CHECK(ui_page() == 0);
  for (int i = 1; i <= 4; i++) { swipe(-300); CHECK(ui_page() == i % 4); }
  swipe(300);
  CHECK(ui_page() == 3);
  CHECK(s_set.page == 0);  // Błędy nie są stroną startową
  swipe(300);
  CHECK(ui_page() == 2 && s_set.page == 2 && s_saves > 0);
}

static void want_follows_the_page(void)
{
  fresh();
  CHECK(s_want == fields(s_set.big, SLOTS_BIG));
  swipe(-300);
  CHECK(s_want == fields(s_set.dial, SLOTS_DIAL));
  swipe(-300);
  CHECK(s_want == fields(s_set.grid, SLOTS_GRID));
}

static void a_label_follows_the_value(void)
{
  fresh();
  s_set.page = 2;
  open_page(2);
  put(F_OIL, 88);
  pages_update(&s_app);
  bool found = false;
  for (uint32_t i = 0; i < lv_obj_get_child_count(s_box); i++)
  {
    lv_obj_t *w = lv_obj_get_child(s_box, i);
    for (uint32_t k = 0; k < lv_obj_get_child_count(w); k++)
    {
      lv_obj_t *c = lv_obj_get_child(w, k);
      found = found || (lv_obj_check_type(c, &lv_label_class) && strcmp(lv_label_get_text(c), "88") == 0);
    }
  }
  CHECK(found);
  close_page();
}

static void dimming_darkens_every_colour(void)
{
  for (int light = 0; light < 2; light++)
    for (int i = 0; i < TH_COUNT; i++)
    {
      theme_set(light, 100);
      const lv_color_t a = theme(i);
      theme_set(light, 20);
      const lv_color_t b = theme(i);
      CHECK(b.red <= a.red / 4 && b.green <= a.green / 4 && b.blue <= a.blue / 4);
      theme_set(light, 0);
      CHECK(lv_color_eq(theme(i), b));  // najmniej 20 %
    }
  theme_set(false, 100);
}

static void pictures(void)
{
  static const char *PAGE[3] = {"bieg", "zegar", "siatka"};
  for (int light = 0; light < 2; light++)
    for (int page = 0; page < 3; page++)
    {
      char name[40];
      fresh();
      s_set.light = (uint8_t)light;
      s_set.page = (uint8_t)page;
      lv_obj_clean(lv_screen_active());
      ui_create(&s_set, changed);
      run(100);
      snprintf(name, sizeof(name), "%s-%s", PAGE[page], light ? "jasny" : "ciemny");
      save(name);
    }
  theme_set(false, 100);
}

int main(int argc, char **argv)
{
  s_dir = argc > 1 ? argv[1] : ".";
  lv_init();
  lv_tick_set_cb(clock_ms);
  lv_display_t *d = lv_display_create(W, H);
  lv_display_set_buffers(d, s_fb, NULL, sizeof(s_fb), LV_DISPLAY_RENDER_MODE_DIRECT);
  lv_display_set_flush_cb(d, flush);
  lv_indev_t *i = lv_indev_create();
  lv_indev_set_type(i, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(i, finger);
  s_set = SETTINGS_DEFAULT;
  sim_state(&s_app, 0);
  ui_create(&s_set, changed);

  // Ta część trwa dłużej, run.sh uruchamia je naraz.
  if (argc > 2 && strcmp(argv[2], "labels") == 0)
  {
    RUN(no_label_leaves_its_box);
    printf("%d failed\n", s_failed);
    return s_failed != 0;
  }
  RUN(every_indicator_is_tappable);
  RUN(swipe_wraps_around);
  RUN(want_follows_the_page);
  RUN(a_label_follows_the_value);
  RUN(dimming_darkens_every_colour);
  RUN(pictures);
  printf("%d failed\n", s_failed);
  return s_failed != 0;
}
