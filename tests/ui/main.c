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
const char *app_version(void) { return "0.1.0"; }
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

// ---------------------------------------------------------------- lista parametrów i panel
static lv_obj_t *find(lv_obj_t *o, const char *text)
{
  for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++)
  {
    lv_obj_t *c = lv_obj_get_child(o, i);
    if (lv_obj_is_hidden(c)) continue;
    if (lv_obj_check_type(c, &lv_label_class) && strcmp(lv_label_get_text(c), text) == 0) return c;
    lv_obj_t *deep = find(c, text);
    if (deep) return deep;
  }
  return NULL;
}
static bool see(const char *text) { return find(lv_screen_active(), text) != NULL; }
static void tap(const char *text)
{
  lv_obj_t *l = find(lv_screen_active(), text);
  if (!l) { printf("     nie ma „%s\"\n", text); CHECK(!"napis na ekranie"); return; }
  lv_area_t a;
  lv_obj_update_layout(lv_screen_active());
  lv_obj_get_coords(l, &a);
  press((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2, 60);
}
#define PICKER "WYBIERZ PARAMETR"
#define PANEL "USTAWIENIA"
static void open_panel(void) { press(400, 200, 3100); }

static void pick_changes_only_that_slot(void)
{
  fresh();
  press(133, 179, 60);
  CHECK(see(PICKER) && s_want == (1u << F_COUNT) - 1);
  tap("DOLOT");
  settings_t want = SETTINGS_DEFAULT;
  want.big[3] = P_INTAKE;
  CHECK(memcmp(&s_set, &want, sizeof(want)) == 0 && s_saves == 1);
  CHECK(!see(PICKER) && see("DOLOT") && !see("OLEJ"));
  CHECK(s_want == fields(s_set.big, SLOTS_BIG));
}

static void strip_offers_nine_values(void)
{
  fresh();
  press(400, 40, 60);
  CHECK(see(PICKER) && see("OBCIĄŻENIE") && see("ZEWN.") && !see("LAUNCH") && !see("BIEG"));
  tap("ZAMKNIJ");
  CHECK(!see(PICKER) && s_saves == 0);
  press(133, 179, 60);
  CHECK(see("LAUNCH") && see("BIEG"));
}

static void picker_closes_after_10_s(void)
{
  fresh();
  press(133, 179, 60);
  run(9000);
  CHECK(see(PICKER));
  run(1200);
  CHECK(!see(PICKER) && s_saves == 0);
}

static void hold_3_s_opens_the_panel_and_not_the_picker(void)
{
  for (int page = 0; page < 4; page++)
  {
    fresh();
    for (int i = 0; i < page; i++) swipe(-300);
    press(133, 179, 3100);
    CHECK(see(PANEL) && !see(PICKER));
    tap("ZAMKNIJ");
    CHECK(!see(PANEL) && ui_page() == page);
  }
}

static void hold_2_9_s_does_not_open_the_panel(void)
{
  fresh();
  press(133, 179, 2900);
  CHECK(!see(PANEL) && see(PICKER));
}

static void panel_closes_after_30_s_without_touch(void)
{
  fresh();
  open_panel();
  run(29000);
  CHECK(see(PANEL));
  press(30, 300, 60);
  run(29000);
  CHECK(see(PANEL));
  run(1500);
  CHECK(!see(PANEL));
}

static void language_changes_all_labels(void)
{
  fresh();
  open_panel();
  tap("English");
  CHECK(s_set.lang == LANG_EN && s_saves == 1 && see("SETTINGS") && see("Brightness") && !see(PANEL));
  tap("CLOSE");
  CHECK(see("OIL") && see("COOLANT") && see("VOLTAGE") && !see("OLEJ"));
}

static uint16_t pixel(theme_id_t id) { return lv_color_to_u16(theme(id)); }
static void theme_and_brightness_redraw(void)
{
  fresh();
  open_panel();
  tap("jasny");
  CHECK(s_set.light == 1 && see(PANEL));
  theme_set(true, 100);
  CHECK(s_fb[5 * W + 400] == pixel(TH_BG));
  lv_obj_t *l = find(lv_screen_active(), PANEL);
  CHECK(lv_color_eq(lv_obj_get_style_text_color(l, 0), theme(TH_TEXT)));
}

static void drag(int from, int to, int y)
{
  s_at = (lv_point_t){from, y};
  s_down = true;
  run(60);
  for (int i = 1; i <= 10; i++) { s_at.x = from + (to - from) * i / 10; run(20); }
}
static void brightness_is_never_below_20(void)
{
  fresh();
  open_panel();
  drag(650, 60, 127);
  CHECK(s_set.bright == 100 && see("20%"));  // zmiana dopiero po puszczeniu
  s_down = false;
  run(100);
  CHECK(s_set.bright == 20 && s_saves == 1 && see(PANEL));
  theme_set(false, 20);
  CHECK(s_fb[90 * W + 400] == pixel(TH_PANEL));
  theme_set(false, 100);
}

static void default_layout_restores_slots_only(void)
{
  fresh();
  s_set.big[3] = P_INTAKE; s_set.dial[0] = P_LAUNCH; s_set.grid[5] = P_LOAD;
  s_set.light = 1; s_set.bright = 60; s_set.page = 1;
  open_panel();
  tap("przywróć domyślny");
  settings_t want = SETTINGS_DEFAULT;
  want.light = 1; want.bright = 60; want.page = 1;
  CHECK(memcmp(&s_set, &want, sizeof(want)) == 0 && s_saves == 1);
}

static void overlays_fit_in_both_languages(void)
{
  for (int lang = 0; lang < LANG_COUNT; lang++)
    for (int k = 0; k < 6; k++)
    {
      s_what = "lista albo panel";
      fresh();
      s_set.lang = (uint8_t)lang;
      if (k == 1) memset(&s_app.car, 0, sizeof(s_app.car));
      if (k == 2) { good_launch(); }
      s_app.log = (log_state_t)(k % 4);
      strcpy(s_app.log_file, "r32_0001.mlg");
      if (k == 1) memset(s_app.up, 0, sizeof(s_app.up));
      press(133, 179, 60);
      check_labels(lv_screen_active());
      run(10500);
      open_panel();
      check_labels(lv_screen_active());
    }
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
  for (int light = 0; light < 2; light++)
  {
    fresh();
    s_set.light = (uint8_t)light;
    s_set.bright = light ? 100 : 76;
    s_app.log = LOG_REC;
    strcpy(s_app.log_file, "r32_0001.mlg");
    open_panel();
    save(light ? "panel-jasny" : "panel-ciemny");
    tap("ZAMKNIJ");
    press(133, 179, 60);
    save(light ? "lista-jasna" : "lista-ciemna");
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
  RUN(pick_changes_only_that_slot);
  RUN(strip_offers_nine_values);
  RUN(picker_closes_after_10_s);
  RUN(hold_3_s_opens_the_panel_and_not_the_picker);
  RUN(hold_2_9_s_does_not_open_the_panel);
  RUN(panel_closes_after_30_s_without_touch);
  RUN(language_changes_all_labels);
  RUN(theme_and_brightness_redraw);
  RUN(brightness_is_never_below_20);
  RUN(default_layout_restores_slots_only);
  RUN(overlays_fit_in_both_languages);
  RUN(pictures);
  printf("%d failed\n", s_failed);
  return s_failed != 0;
}
