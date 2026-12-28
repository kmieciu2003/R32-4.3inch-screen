#include "ui.h"
#include "app.h"
#include "pages.h"
#include "theme.h"
#include "widgets.h"

static settings_t *s_set;
static void (*s_changed)(const settings_t *);
static int s_page;
static bool s_rebuild;
static lv_obj_t *s_root, *s_log, *s_sim;
static app_state_t s_app;  // duży: nie na stosie

static void on_tap(int slot) { (void)slot; }

// Usuwa obiekty strony, więc nigdy z ich własnych zdarzeń (tam: s_rebuild = true).
static void build(void)
{
  s_rebuild = false;
  theme_set(s_set->light, s_set->bright);
  lv_obj_t *scr = lv_screen_active();
  lv_obj_set_style_bg_color(scr, theme(TH_BG), 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  if (s_root != NULL)
  {
    lv_obj_delete(s_root);
  }
  s_root = box_create(scr, 0, 0, lv_pct(100), lv_pct(100));
  pages_create(s_root, s_page, s_set, on_tap);
  s_log = box_create(s_root, 787, 3, 10, 10);
  lv_obj_set_style_radius(s_log, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(s_log, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(s_log, theme(TH_CRIT), 0);
  s_sim = label_create(s_root, &inter_20, theme(TH_WARN));
  lv_label_set_text(s_sim, tr(s_set->lang, T_SIM));
  lv_obj_align(s_sim, LV_ALIGN_BOTTOM_MID, 0, 1);
  app_want(pages_fields());
  ui_tick();
}

static void on_gesture(lv_event_t *e)
{
  (void)e;
  lv_indev_t *finger = lv_indev_active();
  const lv_dir_t dir = lv_indev_get_gesture_dir(finger);
  if (dir != LV_DIR_LEFT && dir != LV_DIR_RIGHT)
  {
    return;
  }
  lv_indev_wait_release(finger);  // machnięcie to nie dotknięcie
  s_page = (s_page + (dir == LV_DIR_LEFT ? 1 : PAGES - 1)) % PAGES;
  if (s_page != PAGE_FAULTS)
  {
    s_set->page = (uint8_t)s_page;
    s_changed(s_set);
  }
  s_rebuild = true;
}

void ui_create(settings_t *s, void (*changed)(const settings_t *))
{
  s_set = s;
  s_changed = changed;
  s_page = s->page;
  s_root = NULL;
  lv_obj_t *scr = lv_screen_active();
  lv_obj_set_scrollable(scr, false);
  lv_obj_remove_event_cb(scr, on_gesture);
  lv_obj_add_event_cb(scr, on_gesture, LV_EVENT_GESTURE, NULL);
  build();
}

void ui_tick(void)
{
  if (s_rebuild)
  {
    build();
    return;
  }
  app_read(&s_app);
  pages_update(&s_app);
  lv_obj_set_hidden(s_log, s_app.log != LOG_REC);
  lv_obj_set_hidden(s_sim, !s_app.sim);
}

int ui_page(void) { return s_page; }
