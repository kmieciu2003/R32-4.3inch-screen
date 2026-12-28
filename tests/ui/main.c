#include "app.h"
#include "chart.h"
#include "check.h"
#include "dtc_text.h"
#include "lvgl.h"
#include "pages.h"
#include "picker.h"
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
static int s_scans, s_clears, s_cleared, s_reads;
bool app_haldex(void) { s_reads++; return true; }
bool app_scan(void) { s_scans++; return true; }
bool app_clear(int module) { s_clears++; s_cleared = module; return true; }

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
  if (page == PAGE_CHART) { chart_create(s_box, &s_set, ui_history(), on_tap); chart_update(&s_app, true); }
  else { pages_create(s_box, page, &s_set, on_tap); pages_update(&s_app); }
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
    for (int k = 0; k < n; k++)
    {
      if (overlap(&a, &seen[k])) printf("     nachodzi na (%d,%d-%d,%d)\n", (int)seen[k].x1, (int)seen[k].y1, (int)seen[k].x2, (int)seen[k].y2);
      ok = ok && !overlap(&a, &seen[k]);
    }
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
    if (k == LOW) for (int f = 0; f < F_COUNT; f++) if (f != F_LEVER && f != F_GEAR && f != F_GEAR_REQ) put(f, -10);
    if (k == HIGH) { put(F_RPM, 7000); put(F_SPEED, 260); put(F_LOAD, 100); put(F_OIL, 150); put(F_DSG, 150); put(F_COOLANT, 130); put(F_VOLT, 15.9f); put(F_INTAKE, 80); put(F_OUTSIDE, 50); put(F_LEVER, LEVER_M); put(F_GEAR, 6); put(F_MAF, 240); put(F_TRIM1, 25); put(F_TRIM2, -25); put(F_SLIP, 1500); s_app.car.sprint.result = 29.9f; }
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
      for (int page = 0; page <= PAGE_CHART; page++)
        for (int p = 0; p < P_COUNT; p++)
        {
          char what[80];
          snprintf(what, sizeof(what), "stan %d, język %d, strona %d, parametr %d", k, lang, page, p);
          s_what = what;
          s_set = SETTINGS_DEFAULT;
          s_set.lang = (uint8_t)lang;
          memset(s_set.big, p, SLOTS_BIG); memset(s_set.dial, p, SLOTS_DIAL); memset(s_set.grid, p, SLOTS_GRID); memset(s_set.chart, p, SLOTS_CHART);
          if (page == PAGE_CHART && !param_charted(p)) continue;
          if (!param_numeric(p)) s_set.big[0] = P_RPM;
          open_page(page);
          check_labels(s_box);
        }
  }
  close_page();
}

static void every_indicator_is_tappable(void)
{
  static const int N[4] = {SLOTS_BIG, SLOTS_DIAL, SLOTS_GRID, SLOTS_CHART};
  static const lv_point_t AT[4][7] = {
      {{400, 40}, {400, 200}, {400, 400}, {133, 179}, {133, 377}, {667, 179}, {667, 377}},
      {{212, 236}, {521, 122}, {704, 122}, {521, 358}, {704, 358}},
      {{136, 122}, {400, 122}, {664, 122}, {136, 358}, {400, 358}, {664, 358}},
      {{200, 420}, {600, 420}},
  };
  s_set = SETTINGS_DEFAULT;
  sim_state(&s_app, 0);
  for (int page = 0; page <= PAGE_CHART; page++)
  {
    open_page(page);
    int n;
    page_params(&s_set, page, &n);
    CHECK(n == N[page]);
    for (int i = 0; i < N[page]; i++)
    {
      s_tapped = -1;
      press(AT[page][i].x, AT[page][i].y, 60);
      CHECK(s_tapped == i);
    }
  }
  close_page();
}

static uint16_t pixel(theme_id_t id) { return lv_color_to_u16(theme(id)); }
static uint32_t fields(const uint8_t *p, int n) { uint32_t f = history_fields(); while (n--) f |= param_fields(p[n]); return f; }
static void fresh(void) { close_page(); memset(ui_history(), 0, sizeof(history_t)); s_set = SETTINGS_DEFAULT; s_saves = 0; sim_state(&s_app, 0); lv_obj_clean(lv_screen_active()); ui_create(&s_set, changed); run(100); }

static void swipe_wraps_around(void)
{
  fresh();
  CHECK(ui_page() == 0);
  for (int i = 1; i <= PAGES; i++) { swipe(-300); CHECK(ui_page() == i % PAGES); }
  swipe(300);
  CHECK(ui_page() == PAGE_FAULTS);
  CHECK(s_set.page == 0);  // Błędy nie są stroną startową
  swipe(300);
  CHECK(ui_page() == PAGE_CHART && s_set.page == PAGE_CHART && s_saves > 0);
}

static void want_follows_the_page(void)
{
  fresh();
  CHECK(s_want == fields(s_set.big, SLOTS_BIG));
  swipe(-300);
  CHECK(s_want == fields(s_set.dial, SLOTS_DIAL));
  swipe(-300);
  CHECK(s_want == fields(s_set.grid, SLOTS_GRID));
  swipe(-300);
  CHECK(s_want == history_fields());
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
#define CHOICE "PARAMETRY"
static void open_panel(void) { press(400, 200, 3100); }

static void turn_to(const char *name);
static void pick_changes_only_that_slot(void)
{
  fresh();
  press(133, 179, 60);
  CHECK(see(PICKER) && s_want == (1u << F_GEAR_NEXT) - 1);
  tap("DOLOT");
  settings_t want = SETTINGS_DEFAULT;
  want.big[3] = P_INTAKE;
  CHECK(memcmp(&s_set, &want, sizeof(want)) == 0 && s_saves == 1);
  CHECK(!see(PICKER) && see("DOLOT") && !see("OLEJ"));
  CHECK(s_want == fields(s_set.big, SLOTS_BIG));
}

static void strip_offers_only_numbers(void)
{
  fresh();
  press(400, 40, 60);
  CHECK(see(PICKER) && see("OBCIĄŻENIE") && see("ZEWN.") && !see("LAUNCH") && !see("BIEG") && !see("BIEG AKT.") && see("1/2 →"));
  tap("1/2 →");
  CHECK(see("SPAL. / 100") && see("KOREKTA 2") && !see("0-100 km/h") && !see("BIEG ZAD."));
  tap("ZAMKNIJ");
  CHECK(!see(PICKER) && s_saves == 0);
  press(133, 179, 60);
  CHECK(see("BIEG") && see("1/2 →"));
  turn_to("LAUNCH");
  CHECK(see("LAUNCH") && see("BIEG AKT.") && see("BIEG ZAD.") && see("SPAL. / H") && see("6.5"));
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
  for (int page = 0; page < PAGES; page++)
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
  s_set.big[3] = P_INTAKE; s_set.dial[0] = P_LAUNCH; s_set.grid[5] = P_LOAD; s_set.chart[1] = P_VOLT;
  s_set.light = 1; s_set.bright = 60; s_set.page = 1;
  open_panel();
  tap("przywróć domyślny");
  settings_t want = SETTINGS_DEFAULT;
  want.light = 1; want.bright = 60; want.page = 1;
  CHECK(memcmp(&s_set, &want, sizeof(want)) == 0 && s_saves == 1);
}

static void open_choice(void) { open_panel(); tap("włączone: 20 z 20"); CHECK(see(CHOICE) && !see(PANEL)); }
static void turn_to(const char *name)
{
  for (int i = 0; i < 6 && !see(name); i++)
    for (int of = 2, done = 0; of < 6 && !done; of++)
      for (int at = 1; at <= of && !done; at++)
      {
        char t[40];
        snprintf(t, sizeof(t), "%d/%d →", at, of);
        if ((done = see(t))) tap(t);
      }
}
static void switch_value(const char *name, const char *state) { turn_to(name); tap(name); tap(state); tap("GOTOWE"); CHECK(see(CHOICE)); }
static void a_switched_off_value_leaves_the_list(void)
{
  fresh();
  open_choice();
  switch_value("DOLOT", "wyłączony");
  switch_value("LAUNCH", "wyłączony");
  CHECK(s_saves == 2 && see(CHOICE) && !settings_offered(&s_set, P_INTAKE) && !settings_offered(&s_set, P_LAUNCH));
  tap("GOTOWE");
  CHECK(see(PANEL) && see("włączone: 18 z 20"));
  tap("ZAMKNIJ");
  press(133, 179, 60);
  CHECK(see(PICKER) && !see("DOLOT") && !see("LAUNCH") && see("ZEWN.") && see("BIEG"));
  tap("ZEWN.");
  CHECK(s_set.big[3] == P_OUTSIDE);  // skrócona lista nadal wybiera to, co napisane
}
static void a_value_can_be_switched_back_on(void)
{
  fresh();
  open_choice();
  switch_value("DOLOT", "wyłączony");
  switch_value("DOLOT", "włączony");
  CHECK(memcmp(&s_set, &SETTINGS_DEFAULT, sizeof(s_set)) == 0);
}
static void a_displayed_value_stays_after_switching_off(void)
{
  fresh();
  settings_offer(&s_set, P_OIL, false);
  CHECK(see("OLEJ"));
  press(133, 179, 60);
  CHECK(see(PICKER) && see("OLEJ"));  // to pole ją pokazuje
  tap("ZAMKNIJ");
  press(133, 377, 60);
  CHECK(see(PICKER) && !see("OLEJ"));
}
static void with_all_off_the_list_still_closes(void)
{
  fresh();
  for (param_t p = 0; p < P_COUNT; p++) settings_offer(&s_set, p, false);
  press(133, 179, 60);
  CHECK(see(PICKER) && see("OLEJ") && !see("DOLOT"));
  tap("ZAMKNIJ");
  CHECK(!see(PICKER));
}
static void the_choice_closes_after_30_s(void)
{
  fresh();
  open_choice();
  run(29000);
  CHECK(see(CHOICE));
  run(1500);
  CHECK(!see(CHOICE) && !see(PANEL));
}

// Wiersze progów na ekranie parametru: 1 min, 2 max, 3 alarm.
static int row_y(int row) { return 84 + row * 74 + 34; }
#define MINUS_X 392
#define PLUS_X 632
#define NONE_X 726
static void limits_change_with_buttons(void)
{
  fresh();
  open_choice();
  tap("OLEJ");
  CHECK(see("70") && see("120") && see("135"));
  press(MINUS_X, row_y(2), 60);
  press(MINUS_X, row_y(2), 60);
  press(PLUS_X, row_y(1), 60);
  CHECK(see("118") && see("71") && s_saves == 3);
  press(NONE_X, row_y(3), 60);
  CHECK(isnan(settings_limit(&s_set, P_OIL, LIMIT_CRIT)) && !see("135"));
  press(MINUS_X, row_y(2), 1600);  // przytrzymanie powtarza
  CHECK(settings_limit(&s_set, P_OIL, LIMIT_WARN) <= 112 && !see(PANEL));
  tap("przywróć domyślne");
  CHECK(see("120") && see("135") && memcmp(&s_set, &SETTINGS_DEFAULT, sizeof(s_set)) == 0);
}
static void limits_reach_every_page(void)
{
  fresh();  // olej 103
  open_choice();
  tap("OLEJ");
  while (settings_limit(&s_set, P_OIL, LIMIT_WARN) > 100) press(MINUS_X, row_y(2), 60);
  tap("GOTOWE"); tap("GOTOWE"); tap("ZAMKNIJ");
  CHECK(lv_color_eq(lv_obj_get_style_border_color(lv_obj_get_parent(find(lv_screen_active(), "OLEJ")), 0), theme(TH_WARN)));
  for (int i = 0; i < PAGE_CHART; i++) swipe(-300);
  CHECK(see("max 100") && !see("max 120"));
}
static void a_value_without_a_scale_has_no_limits(void)
{
  fresh();
  open_choice();
  tap("BIEG");
  CHECK(see("włączony") && !see("przywróć domyślne"));
}

static void pages_are_counted(void)
{
  CHECK(picker_pages(0) == 1 && picker_pages(11) == 1 && picker_per_page(11) == 11);
  CHECK(picker_pages(12) == 2 && picker_per_page(12) == 10 && picker_pages(20) == 2 && picker_pages(21) == 3);
}
static void all_eleven_fit_without_a_page_button(void)
{
  fresh();
  for (param_t p = P_GEAR; p < P_COUNT; p++) settings_offer(&s_set, p, false);
  press(133, 179, 60);
  CHECK(see(PICKER) && see("LAUNCH") && !see("1/1 →") && !see("1/2 →"));
}
// Siatka na 6 pól: 4 parametry, przełącznik stron, zamknięcie.
static void the_picker_turns_pages(void)
{
  picker_cells = 6;
  fresh();
  press(133, 179, 60);  // olej jest czwarty
  CHECK(see("1/5 →") && see("OLEJ") && see("OBROTY") && !see("DSG"));
  tap("1/5 →");
  CHECK(see("2/5 →") && see("DSG") && see("DOLOT") && !see("OLEJ") && s_saves == 0);
  tap("2/5 →");
  CHECK(see("3/5 →") && see("OBCIĄŻENIE") && see("LAUNCH") && see("ZAMKNIJ"));
  tap("3/5 →");
  CHECK(see("4/5 →") && see("BIEG ZAD.") && see("POWIETRZE") && !see("LAUNCH"));
  tap("4/5 →");
  CHECK(see("5/5 →") && see("KOREKTA 1") && see("0-100 km/h") && see("POŚLIZG"));
  tap("5/5 →");
  CHECK(see("1/5 →"));
  tap("1/5 →");
  tap("DOLOT");
  CHECK(s_set.big[3] == P_INTAKE && !see(PICKER));
  press(133, 179, 60);
  CHECK(see("2/5 →") && see("DOLOT"));  // otwiera się tam, gdzie jest bieżący
  picker_cells = PICKER_CELLS;
}
static void switched_off_values_shorten_the_pages(void)
{
  picker_cells = 6;
  fresh();
  for (param_t p = P_DSG; p < P_COUNT; p++) settings_offer(&s_set, p, p == P_LAUNCH);
  press(133, 179, 60);
  CHECK(see(PICKER) && see("OLEJ") && see("LAUNCH") && see("ZAMKNIJ") && !see("1/2 →"));
  picker_cells = PICKER_CELLS;
}
static void the_settings_list_turns_pages_and_stays(void)
{
  picker_cells = 6;
  fresh();
  open_choice();
  CHECK(see("1/5 →"));
  tap("1/5 →");
  tap("PŁYN");
  CHECK(!see(CHOICE));
  tap("GOTOWE");
  CHECK(see(CHOICE) && see("2/5 →") && see("PŁYN"));  // wraca na tę samą stronę
  tap("GOTOWE");
  CHECK(see(PANEL));
  tap("włączone: 20 z 20");
  CHECK(see("1/5 →"));
  picker_cells = PICKER_CELLS;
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
      tap(lang ? "enabled: 20 of 20" : "włączone: 20 z 20");
      check_labels(lv_screen_active());
      for (param_t p = 0; p < P_COUNT; p++)
      {
        turn_to(tr(lang, PARAMS[p].label));
        tap(tr(lang, PARAMS[p].label));
        CHECK(!see(tr(lang, T_CHOICE)));
        check_labels(lv_screen_active());
        tap(tr(lang, T_DONE));
      }
    }
}

// ---------------------------------------------------------------- wykres
static void open_chart(void) { chart_zoom = 0; fresh(); for (int i = 0; i < PAGE_CHART; i++) swipe(-300); CHECK(ui_page() == PAGE_CHART); }
static int plot_x(int i) { return PLOT_X + i * (PLOT_W - 1) / (HISTORY_LEN - 1); }
static int plot_y(param_t p, float v) { return PLOT_Y + (int)lroundf((PLOT_H - 1) * (1 - (v - PARAMS[p].chart_min) / (PARAMS[p].chart_max - PARAMS[p].chart_min))); }
static uint16_t dot(int i, param_t p, float v) { return s_fb[plot_y(p, v) * W + plot_x(i)]; }
static void feed(int n, float oil, float dsg)
{
  while (n--) { if (isnan(oil)) s_app.car.has[F_OIL] = false; else put(F_OIL, oil); put(F_DSG, dsg); history_push(&ui_history()->slow, &s_app.car, s_app.now); }
}
static void redraw(void) { lv_obj_invalidate(lv_screen_active()); lv_refr_now(NULL); }

static void both_lines_follow_their_scales(void)
{
  open_chart();
  s_set.chart[1] = P_DSG;
  feed(HISTORY_LEN / 2, 40, 100);
  feed(HISTORY_LEN / 2, 100, 40);
  redraw();
  CHECK(dot(100, P_OIL, 40) == pixel(TH_ACCENT) && dot(500, P_OIL, 100) == pixel(TH_ACCENT));
  CHECK(dot(100, P_DSG, 100) == pixel(TH_SERIES2) && dot(500, P_DSG, 40) == pixel(TH_SERIES2));
  CHECK(see("OLEJ") && see("max 120") && see("min 70") && see("max 115") && see("min 50") && see("-10 min") && see("teraz"));
}
static void a_gap_is_not_bridged(void)
{
  open_chart();
  feed(200, 90, 40);
  feed(200, NAN, 40);
  feed(200, 90, 40);
  redraw();
  CHECK(dot(100, P_OIL, 92) != pixel(TH_ACCENT) && dot(100, P_OIL, 90) == pixel(TH_ACCENT));
  CHECK(dot(300, P_OIL, 90) != pixel(TH_ACCENT) && dot(500, P_OIL, 90) == pixel(TH_ACCENT));
}
static void values_off_the_scale_stay_on_the_edge(void)
{
  open_chart();
  feed(HISTORY_LEN, 10, 300);
  redraw();
  CHECK(dot(300, P_OIL, 30) == pixel(TH_ACCENT) && dot(300, P_DSG, 150) == pixel(TH_SERIES2));
}
static void history_grows_on_every_page(void)
{
  fresh();
  for (int page = 0; page < PAGES; page++)
  {
    const int before = ui_history()->slow.n;
    for (int k = 0; k < 40; k++) { s_app.now += 50; put(F_OIL, 50); run(50); }
    CHECK(ui_history()->slow.n == before + 2);
    swipe(-300);
  }
}
static void a_new_sample_redraws_the_line(void)
{
  open_chart();
  feed(HISTORY_LEN, 60, 40);
  redraw();
  for (int k = 0; k < 40; k++) { s_app.now += 1000; put(F_OIL, 130); put(F_DSG, 40); run(50); }
  CHECK(dot(HISTORY_LEN - 10, P_OIL, 130) == pixel(TH_ACCENT));
}
static void chart_tiles_open_the_list_of_numbers(void)
{
  open_chart();
  press(600, 420, 60);
  CHECK(see(PICKER) && see("OBCIĄŻENIE") && !see("LAUNCH") && !see("BIEG") && see("BIEG AKT.") && see("1/2 →"));
  tap("NAPIĘCIE");
  CHECK(s_set.chart[1] == P_VOLT && s_set.chart[0] == P_OIL && ui_page() == PAGE_CHART);
  CHECK(see("14.2") && see("max 15") && see("min 12") && see("11.5") && see("16"));
}

static void both_gears_go_on_the_chart(void)
{
  open_chart();
  press(200, 420, 60);
  turn_to("BIEG ZAD.");
  tap("BIEG ZAD.");
  press(600, 420, 60);
  turn_to("BIEG AKT.");
  tap("BIEG AKT.");
  CHECK(s_set.chart[0] == P_GEAR_REQ && s_set.chart[1] == P_GEAR && ui_page() == PAGE_CHART);
  CHECK(see("BIEG ZAD.") && see("BIEG AKT.") && see("6"));
  memset(ui_history(), 0, sizeof(history_t));
  for (int i = 0; i < HISTORY_LEN; i++)
  {
    put(F_GEAR_REQ, (float)(i / 100 + 1));
    put(F_GEAR, (float)(i < 20 ? 1 : (i - 20) / 100 + 1));  // tu zadany wyprzedza o 20 s, żeby było to widać na obrazie
    history_push(&ui_history()->slow, &s_app.car, s_app.now);
  }
  redraw();
  CHECK(dot(110, P_GEAR_REQ, 2) == pixel(TH_ACCENT) && dot(110, P_GEAR, 1) == pixel(TH_SERIES2));
  CHECK(dot(550, P_GEAR_REQ, 6) == pixel(TH_ACCENT));
  save("wykres-biegi");
}
#define ZOOM_OUT 366
#define ZOOM_IN 434
static void plus_and_minus_change_the_period(void)
{
  open_chart();
  static const char *const FROM[ZOOMS] = {"-10 min", "-4 min", "-2 min", "-1 min", "-30 s"}, *const HALF[ZOOMS] = {"-5 min", "-2 min", "-1 min", "-30 s", "-15 s"};
  for (int z = 0; z < ZOOMS; z++)
  {
    CHECK(chart_zoom == z && see(FROM[z]) && see(HALF[z]) && see("teraz"));
    press(ZOOM_IN, 420, 60);
  }
  CHECK(chart_zoom == ZOOMS - 1 && see("-30 s"));  // dalej się nie da
  swipe(-300); swipe(300);
  CHECK(ui_page() == PAGE_CHART && see("-30 s"));  // zostaje po zmianie strony
  for (int z = 0; z < ZOOMS + 1; z++) press(ZOOM_OUT, 420, 60);
  CHECK(chart_zoom == 0 && see("-10 min") && !see(PICKER));
  press(ZOOM_IN, 420, 3100);
  CHECK(see(PANEL) && chart_zoom == 0);  // przytrzymanie nadal otwiera ustawienia
}
static void a_gear_change_is_clear_when_zoomed_in(void)
{
  open_chart();
  s_set.chart[0] = P_GEAR_REQ; s_set.chart[1] = P_GEAR;
  swipe(-300); swipe(300);
  chart_zoom = ZOOMS - 1;
  swipe(-300); swipe(300);
  for (int i = 0; i < 150; i++)
  {
    put(F_GEAR_REQ, i < 75 ? 3 : 4); put(F_GEAR, i < 82 ? 3 : 4);  // 1,4 s później
    history_push(&ui_history()->fast, &s_app.car, s_app.now);
  }
  redraw();
  int apart = 0, line = 0;
  for (int x = PLOT_X; x < PLOT_X + PLOT_W; x++)
  {
    const bool four = s_fb[plot_y(P_GEAR_REQ, 4) * W + x] == pixel(TH_ACCENT), three = s_fb[plot_y(P_GEAR, 3) * W + x] == pixel(TH_SERIES2);
    apart += four && three;
    line += four || s_fb[plot_y(P_GEAR, 3) * W + x] == pixel(TH_ACCENT);
  }
  CHECK(apart >= 24 && apart <= 40);
  CHECK(line >= PLOT_W - 4);  // próbki są co 4,5 piksela, a linia ciągła
  save("wykres-zoom");
}
static void holding_a_chart_tile_opens_the_panel(void)
{
  open_chart();
  press(200, 420, 3100);
  CHECK(see(PANEL) && !see(PICKER));
}
static void the_chart_spans_the_screen(void)
{
  open_chart();
  feed(HISTORY_LEN, 100, 40);
  redraw();
  int n = 0;
  for (int x = 0; x < W; x++) n += s_fb[plot_y(P_OIL, 100) * W + x] == pixel(TH_ACCENT);
  CHECK(n >= 660);  // ciągła linia, bez dziur między kolumnami
}
static void the_number_keeps_its_size(void)
{
  open_chart();
  const lv_font_t *f[2];
  for (int i = 0; i < 2; i++)
  {
    put(F_OIL, i ? 100 : 99);
    run(100);
    lv_obj_t *l = find(lv_screen_active(), i ? "100" : "99");
    CHECK(l != NULL);
    f[i] = l ? lv_obj_get_style_text_font(l, 0) : NULL;
  }
  CHECK(f[0] == f[1] && f[0] == &inter_76);
}

// ---------------------------------------------------------------- błędy
static int module_index(uint8_t addr) { for (int i = 0; i < SCAN_MODULES; i++) if (SCAN_ADDR[i] == addr) return i; return -1; }
static void codes(uint8_t addr, int n, const dtc_t *c)
{
  scan_module_t *m = &s_app.scan.m[module_index(addr)];
  m->state = SCAN_OK;
  m->n = n;
  memcpy(m->code, c, sizeof(*c) * n);
}
static void open_faults(void)
{
  fresh();
  s_scans = s_clears = 0;
  s_cleared = -1;
  for (int i = 0; i < SCAN_MODULES; i++) s_app.scan.m[i].state = SCAN_OK;
  codes(0x01, 3, (dtc_t[]){{0x0491, 0x62, true}, {0x0492, 0x62, true}, {0x1114, 0x23, true}});
  codes(0x03, 1, (dtc_t[]){{2214, 0x23, false}});
  swipe(300);
  CHECK(ui_page() == PAGE_FAULTS);
}
static void swipe_nothing(int x, int y, uint32_t ms) { s_at = (lv_point_t){x, y}; s_down = true; run(ms); }
#define CLEAR_X 620
#define CLEAR_Y 46

static void opening_the_page_does_not_scan(void)
{
  open_faults();
  run(5000);
  CHECK(s_scans == 0 && s_clears == 0 && s_want == history_fields());
  tap("SKANUJ");
  CHECK(s_scans == 1);
}

static void clear_needs_two_full_seconds(void)
{
  open_faults();
  tap("ABS");
  CHECK(see("02214") && see("KASUJ: trzymaj 2 s"));
  press(CLEAR_X, CLEAR_Y, 1900);
  CHECK(s_clears == 0);
  press(CLEAR_X, CLEAR_Y, 60);  // przerwane przytrzymanie zaczyna się od nowa
  CHECK(s_clears == 0);
  press(CLEAR_X, CLEAR_Y, 2100);
  CHECK(s_clears == 1 && s_cleared == 2);
}

static void sliding_off_cancels_the_clear(void)
{
  open_faults();
  tap("silnik");
  swipe_nothing(CLEAR_X, CLEAR_Y, 1500);
  s_at.y = 200;
  run(1500);
  s_at.y = CLEAR_Y;
  run(700);
  s_down = false;
  run(100);
  CHECK(s_clears == 0 && see("16875"));
}

static void holding_clear_4_s_does_not_open_the_panel(void)
{
  open_faults();
  tap("silnik");
  press(CLEAR_X, CLEAR_Y, 4000);
  CHECK(s_clears == 1 && s_cleared == 0 && !see(PANEL));
  drag(CLEAR_X, 480, CLEAR_Y);  // ruch po przycisku nie zmienia strony
  s_down = false;
  run(100);
  CHECK(ui_page() == PAGE_FAULTS && see("16875"));
}

static void buttons_are_dead_while_busy(void)
{
  open_faults();
  tap("silnik");
  s_app.scan.busy = true;
  s_app.scan.current = 4;
  run(100);
  press(CLEAR_X, CLEAR_Y, 2500);
  CHECK(s_clears == 0);
  tap("←");
  CHECK(see("5/18"));
  tap("5/18");
  CHECK(s_scans == 0);
  s_app.scan.clearing = true;
  run(100);
  CHECK(see("kasowanie…") && !see("5/18"));
}

static void failed_clear_is_shown(void)
{
  open_faults();
  s_app.scan.m[2].clear_failed = true;
  tap("ABS");
  CHECK(see("NIE SKASOWANO") && see("02214"));
  s_app.scan.m[2].n = 0;
  run(100);
  CHECK(see("NIE SKASOWANO"));
  tap("←");
  s_app.scan.m[2].n = 0;
  run(100);
  lv_obj_t *l = find(lv_screen_active(), "ABS");
  CHECK(!find(lv_obj_get_parent(l), "OK") && find(lv_obj_get_parent(l), "błąd"));
}

static void twelve_codes_scroll(void)
{
  open_faults();
  dtc_t many[12];
  for (int i = 0; i < 12; i++) many[i] = (dtc_t){(uint16_t)(1000 + i), 0x62, false};
  many[0] = (dtc_t){16875, 0x62, false};
  codes(0x07, 12, many);
  tap("zegary");
  lv_obj_update_layout(lv_screen_active());
  lv_obj_t *l = find(lv_screen_active(), dtc_description(LANG_PL, "16875"));
  CHECK(l != NULL);
  if (!l) return;
  lv_area_t a, card;
  lv_obj_get_coords(l, &a);
  lv_obj_get_coords(lv_obj_get_parent(l), &card);
  CHECK(inside(&a, &card));
  lv_obj_t *last = find(lv_screen_active(), "01011");
  CHECK(last != NULL);
  lv_area_t before, after;
  lv_obj_get_coords(last, &before);
  CHECK(before.y1 > H);
  for (int k = 0; k < 6; k++)
  {
    s_at = (lv_point_t){400, 440};
    s_down = true;
    run(40);
    for (int i = 0; i < 10; i++) { s_at.y -= 30; run(20); }
    s_down = false;
    run(800);
  }
  lv_obj_get_coords(last, &after);
  CHECK(after.y2 < H && after.y1 > 90 && ui_page() == PAGE_FAULTS);
  save("bledy-12-kodow");
}

static void ignored_codes_are_not_counted(void)
{
  open_faults();
  codes(0x20, 2, (dtc_t[]){{1495, 0x62, false}, {1499, 0x62, false}});
  run(100);
  CHECK(see("błędy: 4 · moduły: 2"));
  CHECK(find(lv_obj_get_parent(find(lv_screen_active(), "Bordnetz")), "OK") != NULL);
  tap("Bordnetz");
  CHECK(!see("01495") && see("błędy: 0 · 0x20 · ukryte: 2") && see("brak zapisanych błędów"));
}

static void skipped_abs_shows_its_wrapped_reason(void)
{
  open_faults();
  s_app.scan.m[2] = (scan_module_t){.state = SCAN_SKIPPED};
  run(100);
  CHECK(see("pominięty"));
  tap("ABS");
  lv_obj_t *l = find(lv_screen_active(), tr(LANG_PL, T_ABS_REASON));
  CHECK(l != NULL && !see("KASUJ: trzymaj 2 s"));
  if (!l) return;
  lv_area_t a, card;
  lv_obj_get_coords(l, &a);
  lv_obj_get_coords(lv_obj_get_parent(l), &card);
  CHECK(lv_area_get_height(&a) > inter_20.line_height && inside(&a, &card));  // zawinięty, w karcie
}

static void colour_tells_active_from_stored(void)
{
  open_faults();
  lv_obj_t *engine = lv_obj_get_parent(find(lv_screen_active(), "silnik")), *abs = lv_obj_get_parent(find(lv_screen_active(), "ABS"));
  CHECK(lv_color_eq(lv_obj_get_style_border_color(engine, 0), theme(TH_CRIT)));
  CHECK(lv_color_eq(lv_obj_get_style_border_color(abs, 0), theme(TH_WARN)));
}

static void haldex_has_a_button_for_its_data(void)
{
  open_faults();
  s_reads = 0;
  tap("silnik");
  CHECK(!see("ODCZYTAJ DANE"));
  swipe(-300); swipe(300);
  tap("Haldex");
  CHECK(see("ODCZYTAJ DANE") && see("Tylko na postoju, ok. 20 s.") && s_reads == 0);
  tap("ODCZYTAJ DANE");
  CHECK(s_reads == 1);
  s_app.scan.busy = s_app.scan.reading = true; s_app.scan.current = 6; s_app.scan.data = SCAN_WAIT; s_app.scan.group = 37; s_app.scan.groups = 12;
  run(200);
  CHECK(see("grupa 37 z 255, odczytane: 12") && !see("KASUJ: trzymaj 2 s"));
  tap("ODCZYTAJ DANE");
  CHECK(s_reads == 1);  // drugi raz dopiero po zakończeniu
  check_labels(lv_screen_active());
  s_app.scan.busy = s_app.scan.reading = false; s_app.scan.data = SCAN_OK; s_app.scan.groups = 14;
  run(200);
  CHECK(see("gotowe, odczytane grupy: 14"));
  save("haldex");
  s_app.scan.data = SCAN_SKIPPED;
  run(200);
  CHECK(see("przerwane: auto jedzie albo brak prędkości"));
  check_labels(lv_screen_active());
  s_app.scan.data = SCAN_NONE;
}
static void leaving_the_page_closes_the_module(void)
{
  open_faults();
  tap("silnik");
  swipe(-300);
  CHECK(ui_page() == 0);
  swipe(300);
  CHECK(see("SKANUJ") && !see("16875"));
}

static void faults_fit_in_both_languages(void)
{
  s_what = "błędy";
  for (int lang = 0; lang < LANG_COUNT; lang++)
    for (int st = SCAN_NONE; st <= SCAN_SKIPPED; st++)
      for (int busy = 0; busy < 3; busy++)
      {
        open_faults();
        s_set.lang = (uint8_t)lang;
        open_panel();
        tap(tr(lang, T_CLOSE));
        for (int i = 0; i < SCAN_MODULES; i++) s_app.scan.m[i] = (scan_module_t){.state = st};
        s_app.scan.busy = busy > 0;
        s_app.scan.clearing = busy > 1;
        s_app.scan.current = 17;
        run(100);
        check_labels(lv_screen_active());
      }
}

static void past(uint32_t now) { app_state_t a; for (int i = HISTORY_LEN - 1; i >= 0; i--) { sim_state(&a, now - (uint32_t)i * 1000); history_push(&ui_history()->slow, &a.car, a.now); } ui_history()->slow.started = false; }
static void pictures(void)
{
  static const char *PAGE[4] = {"bieg", "zegar", "siatka", "wykres"};
  for (int light = 0; light < 2; light++)
    for (int page = 0; page <= PAGE_CHART; page++)
    {
      char name[40];
      fresh();
      if (page == PAGE_CHART) { past(1330000); sim_state(&s_app, 1330000); }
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
    tap("włączone: 20 z 20");
    switch_value("DOLOT", "wyłączony");
    switch_value("LAUNCH", "wyłączony");
    save(light ? "wybor-jasny" : "wybor-ciemny");
    turn_to("OLEJ");
    tap("OLEJ");
    save(light ? "parametr-jasny" : "parametr-ciemny");
    tap("GOTOWE");
    tap("GOTOWE");
    memset(s_set.hidden, 0, sizeof(s_set.hidden));
    tap("ZAMKNIJ");
    press(133, 179, 60);
    save(light ? "lista-jasna" : "lista-ciemna");
  }
  fresh();
  past(1330000);
  sim_state(&s_app, 1330000);
  s_set.page = PAGE_CHART; s_set.lang = LANG_EN; s_set.chart[0] = P_RPM; s_set.chart[1] = P_LOAD;
  lv_obj_clean(lv_screen_active());
  ui_create(&s_set, changed);
  run(100);
  save("wykres-obroty");
  fresh();
  s_set.big[3] = P_GEAR; s_set.big[5] = P_GEAR_REQ;
  s_set.lang = LANG_PL;
  open_panel();
  tap("ZAMKNIJ");
  save("biegi");
  press(133, 179, 60);
  save("lista-strony");
  for (int light = 0; light < 2; light++)
  {
    fresh();
    s_set.light = (uint8_t)light;
    sim_scan(1000);
    sim_state(&s_app, 60000);
    swipe(300);
    save(light ? "bledy-jasny" : "bledy-ciemny");
    tap("silnik");
    swipe_nothing(CLEAR_X, CLEAR_Y, 1000);
    save(light ? "modul-jasny" : "modul-ciemny");
    s_down = false;
    run(100);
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
  RUN(strip_offers_only_numbers);
  RUN(picker_closes_after_10_s);
  RUN(hold_3_s_opens_the_panel_and_not_the_picker);
  RUN(hold_2_9_s_does_not_open_the_panel);
  RUN(panel_closes_after_30_s_without_touch);
  RUN(language_changes_all_labels);
  RUN(theme_and_brightness_redraw);
  RUN(brightness_is_never_below_20);
  RUN(default_layout_restores_slots_only);
  RUN(a_switched_off_value_leaves_the_list);
  RUN(a_value_can_be_switched_back_on);
  RUN(a_displayed_value_stays_after_switching_off);
  RUN(with_all_off_the_list_still_closes);
  RUN(the_choice_closes_after_30_s);
  RUN(limits_change_with_buttons);
  RUN(limits_reach_every_page);
  RUN(a_value_without_a_scale_has_no_limits);
  RUN(pages_are_counted);
  RUN(all_eleven_fit_without_a_page_button);
  RUN(the_picker_turns_pages);
  RUN(switched_off_values_shorten_the_pages);
  RUN(the_settings_list_turns_pages_and_stays);
  RUN(overlays_fit_in_both_languages);
  RUN(both_lines_follow_their_scales);
  RUN(a_gap_is_not_bridged);
  RUN(values_off_the_scale_stay_on_the_edge);
  RUN(history_grows_on_every_page);
  RUN(a_new_sample_redraws_the_line);
  RUN(chart_tiles_open_the_list_of_numbers);
  RUN(the_number_keeps_its_size);
  RUN(both_gears_go_on_the_chart);
  RUN(plus_and_minus_change_the_period);
  RUN(a_gear_change_is_clear_when_zoomed_in);
  RUN(holding_a_chart_tile_opens_the_panel);
  RUN(the_chart_spans_the_screen);
  RUN(opening_the_page_does_not_scan);
  RUN(clear_needs_two_full_seconds);
  RUN(sliding_off_cancels_the_clear);
  RUN(holding_clear_4_s_does_not_open_the_panel);
  RUN(buttons_are_dead_while_busy);
  RUN(failed_clear_is_shown);
  RUN(twelve_codes_scroll);
  RUN(ignored_codes_are_not_counted);
  RUN(skipped_abs_shows_its_wrapped_reason);
  RUN(colour_tells_active_from_stored);
  RUN(haldex_has_a_button_for_its_data);
  RUN(leaving_the_page_closes_the_module);
  RUN(faults_fit_in_both_languages);
  RUN(pictures);
  printf("%d failed\n", s_failed);
  return s_failed != 0;
}
