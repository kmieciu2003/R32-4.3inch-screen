#include "ui.h"
#include "app.h"
#include "chart.h"
#include "choice.h"
#include "faults.h"
#include "pages.h"
#include "panel.h"
#include "param.h"
#include "picker.h"
#include "theme.h"
#include "widgets.h"

#define HOLD_MS 3000
#define PICKER_IDLE_MS 10000
#define PANEL_IDLE_MS 30000

typedef enum { V_PAGE, V_PICKER, V_PANEL, V_CHOICE, V_PARAM } view_t;

static settings_t *s_set;
static void (*s_changed)(const settings_t *);
static int s_page;
static view_t s_view;
static int s_module = -1;  // moduł otwarty na stronie Błędy
static int s_slot;       // pole, dla którego otwarto listę
static int s_list_page;  // strona listy parametrów; -1: ta z bieżącym
static param_t s_param;  // otwarty w ustawieniach
static bool s_restored;  // właśnie przywrócono układ
static bool s_rebuild;
static lv_obj_t *s_root, *s_log, *s_sim;
static app_state_t s_app;  // duży: nie na stosie
static history_t s_history;

// Budowa usuwa obiekty, więc nigdy nie dzieje się w ich własnych zdarzeniach: tam tylko show().
static void show(view_t v)
{
  s_view = v;
  s_rebuild = true;
}

static void on_tap(int slot)
{
  s_slot = slot;
  s_list_page = -1;
  show(V_PICKER);
}

static void on_picked(param_t p)
{
  int n;
  uint8_t *params = page_params(s_set, s_page, &n);
  if (p < P_COUNT && s_slot < n && params[s_slot] != p)
  {
    params[s_slot] = (uint8_t)p;
    s_changed(s_set);
  }
  show(V_PAGE);
}

static void on_setting(bool restored)
{
  s_restored = restored;
  s_changed(s_set);
  show(V_PANEL);
}

static void on_module(int module)
{
  s_module = module;
  show(V_PAGE);
}

static void on_closed(void) { show(V_PAGE); }
static void on_choice(void) { show(V_CHOICE); }
static void on_choice_open(void)
{
  s_list_page = 0;
  show(V_CHOICE);
}
static void on_list_page(int page)
{
  s_list_page = page;
  show(s_view);
}
static void on_param(param_t p)
{
  s_param = p;
  show(V_PARAM);
}
static void on_param_changed(void) { s_changed(s_set); }
static void on_choice_done(void) { show(V_PANEL); }

static void build(void)
{
  s_rebuild = false;
  theme_set(s_set->light, s_set->bright);
  settings_apply(s_set);
  lv_obj_t *scr = lv_screen_active();
  lv_obj_set_style_bg_color(scr, theme(TH_BG), 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  if (s_root != NULL)
  {
    lv_obj_delete(s_root);
  }
  s_root = box_create(scr, 0, 0, lv_pct(100), lv_pct(100));
  lv_obj_set_event_bubble(s_root, true);  // przytrzymanie pola ma dojść do on_hold
  uint32_t want = 0;  // na listach: wszystko, co da się pokazać; pola tylko do logu nie zwalniają odczytu
  for (param_t p = 0; p < P_COUNT; p++)
  {
    want |= param_fields(p);
  }
  if (s_view == V_PAGE && s_page == PAGE_FAULTS)
  {
    faults_create(s_root, s_module, s_set->lang, on_module);
    want = 0;
  }
  else if (s_view == V_PAGE && s_page == PAGE_CHART)
  {
    chart_create(s_root, s_set, &s_history, on_tap);
    want = 0;
  }
  else if (s_view == V_PAGE)
  {
    pages_create(s_root, s_page, s_set, on_tap);
    want = pages_fields();
  }
  else if (s_view == V_PICKER)
  {
    int n;
    picker_create(s_root, page_params(s_set, s_page, &n)[s_slot], s_page == PAGE_CHART ? param_charted : s_page == 0 && s_slot == 0 ? param_numeric : NULL, s_set, s_list_page, on_picked, on_list_page);
  }
  else if (s_view == V_CHOICE)
  {
    choice_create(s_root, s_set, s_list_page, on_param, on_choice_done, on_list_page);
  }
  else if (s_view == V_PARAM)
  {
    param_create(s_root, s_set, s_param, on_param_changed, on_choice);
  }
  else
  {
    panel_create(s_root, s_set, s_restored, on_setting, on_closed, on_choice_open);
  }
  s_restored = false;
  s_log = box_create(s_root, 784, 2, 14, 14);
  lv_obj_set_style_radius(s_log, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(s_log, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(s_log, theme(TH_CRIT), 0);
  s_sim = label_create(s_root, &inter_20, theme(TH_WARN));
  lv_label_set_text(s_sim, tr(s_set->lang, T_SIM));
  const bool chart = s_view == V_PAGE && s_page == PAGE_CHART;  // na dole są tam kafelki
  lv_obj_align(s_sim, chart ? LV_ALIGN_TOP_MID : LV_ALIGN_BOTTOM_MID, 0, chart ? -1 : 1);
  app_want(want | history_fields());
  ui_tick();
}

static void on_gesture(lv_event_t *e)
{
  (void)e;
  lv_indev_t *finger = lv_indev_active();
  if (s_view != V_PAGE)
  {
    return;
  }
  const lv_dir_t dir = lv_indev_get_gesture_dir(finger);
  if (dir != LV_DIR_LEFT && dir != LV_DIR_RIGHT)
  {
    return;
  }
  lv_indev_wait_release(finger);  // machnięcie to nie dotknięcie
  s_module = -1;
  s_page = (s_page + (dir == LV_DIR_LEFT ? 1 : PAGES - 1)) % PAGES;
  if (s_page != PAGE_FAULTS)
  {
    s_set->page = (uint8_t)s_page;
    s_changed(s_set);
  }
  show(V_PAGE);
}

static void on_hold(lv_event_t *e)
{
  (void)e;
  if (s_view == V_PAGE)
  {
    lv_indev_wait_release(lv_indev_active());  // puszczenie palca nie otworzy listy
    show(V_PANEL);
  }
}

void ui_create(settings_t *s, void (*changed)(const settings_t *))
{
  s_set = s;
  s_changed = changed;
  s_page = s->page;
  s_root = NULL;
  s_view = V_PAGE;
  s_module = -1;
  for (lv_indev_t *i = lv_indev_get_next(NULL); i != NULL; i = lv_indev_get_next(i))
  {
    lv_indev_set_long_press_time(i, HOLD_MS);
  }
  lv_obj_t *scr = lv_screen_active();
  lv_obj_set_scrollable(scr, false);
  lv_obj_remove_event_cb(scr, on_gesture);
  lv_obj_add_event_cb(scr, on_gesture, LV_EVENT_GESTURE, NULL);
  lv_obj_remove_event_cb(scr, on_hold);
  lv_obj_add_event_cb(scr, on_hold, LV_EVENT_LONG_PRESSED, NULL);
  build();
}

void ui_tick(void)
{
  const uint32_t idle = lv_display_get_inactive_time(NULL);
  if (!s_rebuild && ((s_view == V_PICKER && idle > PICKER_IDLE_MS) || ((s_view == V_PANEL || s_view == V_CHOICE || s_view == V_PARAM) && idle > PANEL_IDLE_MS)))
  {
    show(V_PAGE);
  }
  if (s_rebuild)
  {
    build();
    return;
  }
  app_read(&s_app);
  const bool new_sample = history_tick(&s_history, &s_app.car, s_app.now);
  switch (s_view)
  {
  case V_PAGE:
    if (s_page == PAGE_FAULTS)
    {
      faults_update(&s_app);
    }
    else if (s_page == PAGE_CHART)
    {
      chart_update(&s_app, new_sample);
    }
    else
    {
      pages_update(&s_app);
    }
    break;
  case V_PICKER: picker_update(&s_app); break;
  case V_PANEL: panel_update(&s_app); break;
  case V_CHOICE: break;
  case V_PARAM: param_update(&s_app); break;
  }
  lv_obj_set_hidden(s_log, s_app.log != LOG_REC || s_view == V_PANEL);
  lv_obj_set_hidden(s_sim, !s_app.sim || s_view != V_PAGE);
}

int ui_page(void) { return s_page; }
history_t *ui_history(void) { return &s_history; }
