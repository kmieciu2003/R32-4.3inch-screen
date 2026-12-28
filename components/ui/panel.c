#include "panel.h"
#include "theme.h"
#include "widgets.h"

#include <stdio.h>
#include <string.h>

static settings_t *s_set;
static void (*s_changed)(bool);
static void (*s_closed)(void);
static lv_obj_t *s_pct, *s_name[R32_CHANNELS], *s_state[R32_CHANNELS], *s_info;

static void on_close(lv_event_t *e) { (void)e; s_closed(); }
static void on_light(lv_event_t *e) { s_set->light = (uint8_t)(intptr_t)lv_event_get_user_data(e); s_changed(false); }
static void on_lang(lv_event_t *e) { s_set->lang = (uint8_t)(intptr_t)lv_event_get_user_data(e); s_changed(false); }

static void on_restore(lv_event_t *e)
{
  (void)e;
  memcpy(s_set->big, SETTINGS_DEFAULT.big, sizeof(s_set->big));
  memcpy(s_set->dial, SETTINGS_DEFAULT.dial, sizeof(s_set->dial));
  memcpy(s_set->grid, SETTINGS_DEFAULT.grid, sizeof(s_set->grid));
  memcpy(s_set->chart, SETTINGS_DEFAULT.chart, sizeof(s_set->chart));
  s_changed(true);
}

static void show_pct(int pct)
{
  char t[8];
  snprintf(t, sizeof(t), "%d%%", pct);
  label_put(s_pct, t, &inter_32, 758, 52, RIGHT);
}

static void on_slider(lv_event_t *e)
{
  const int pct = lv_slider_get_value(lv_event_get_target_obj(e));
  show_pct(pct);
  if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED && pct != s_set->bright)
  {
    s_set->bright = (uint8_t)pct;  // dopiero po puszczeniu: przerysowanie całości trwa ok. 150 ms
    s_changed(false);
  }
}

static lv_obj_t *row(lv_obj_t *parent, int y, const char *name)
{
  lv_obj_t *r = box_create(parent, 12, y, 776, 84);
  card_style(r, false);
  label_put(label_create(r, &inter_24, theme(TH_TEXT)), name, &inter_24, 18, 50, LEFT);
  return r;
}

static void button(lv_obj_t *parent, int x, int y, int w, const char *text, bool on, lv_event_cb_t cb, int arg)
{
  lv_obj_t *b = button_create(parent, x, y, w, 64, on);
  lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, (void *)(intptr_t)arg);
  label_put(label_create(b, &inter_24, theme(on ? TH_ACCENT : TH_LABEL)), text, &inter_24, w / 2, 41, MIDDLE);
}

void panel_create(lv_obj_t *parent, settings_t *s, bool restored, void (*changed)(bool), void (*closed)(void))
{
  s_set = s;
  s_changed = changed;
  s_closed = closed;
  const lang_t l = s->lang;
  label_put(label_create(parent, &inter_32, theme(TH_TEXT)), tr(l, T_SETTINGS), &inter_32, 20, 54, LEFT);
  button(parent, 608, 10, 180, tr(l, T_CLOSE), false, on_close, 0);

  lv_obj_t *r = row(parent, 86, tr(l, T_BRIGHTNESS));
  lv_obj_t *sl = lv_slider_create(r);
  lv_obj_remove_style_all(sl);
  lv_obj_set_pos(sl, 190, 33);
  lv_obj_set_size(sl, 440, 14);
  lv_obj_set_ext_click_area(sl, 26);
  lv_slider_set_range(sl, BRIGHT_MIN, 100);
  lv_slider_set_value(sl, s->bright, LV_ANIM_OFF);
  static const lv_part_t PARTS[] = {LV_PART_MAIN, LV_PART_INDICATOR, LV_PART_KNOB};
  for (int i = 0; i < 3; i++)
  {
    lv_obj_set_style_bg_opa(sl, LV_OPA_COVER, PARTS[i]);
    lv_obj_set_style_bg_color(sl, theme(PARTS[i] == LV_PART_MAIN ? TH_TRACK : TH_ACCENT), PARTS[i]);
    lv_obj_set_style_radius(sl, LV_RADIUS_CIRCLE, PARTS[i]);
  }
  lv_obj_set_style_pad_all(sl, 15, LV_PART_KNOB);
  lv_obj_add_event_cb(sl, on_slider, LV_EVENT_VALUE_CHANGED, NULL);
  lv_obj_add_event_cb(sl, on_slider, LV_EVENT_RELEASED, NULL);
  lv_obj_add_event_cb(sl, on_slider, LV_EVENT_PRESS_LOST, NULL);
  s_pct = label_create(r, &inter_32, theme(TH_TEXT));
  show_pct(s->bright);

  r = row(parent, 178, tr(l, T_THEME));
  button(r, 408, 8, 170, tr(l, T_DARK), !s->light, on_light, 0);
  button(r, 588, 8, 170, tr(l, T_LIGHT), s->light, on_light, 1);
  r = row(parent, 270, tr(l, T_LANGUAGE));
  button(r, 408, 8, 170, "polski", l == LANG_PL, on_lang, LANG_PL);
  button(r, 588, 8, 170, "English", l == LANG_EN, on_lang, LANG_EN);
  r = row(parent, 362, tr(l, T_LAYOUT));
  button(r, 408, 8, 350, tr(l, T_RESTORE), restored, on_restore, 0);

  for (int i = 0; i < R32_CHANNELS; i++)
  {
    s_name[i] = label_create(parent, &inter_20, theme(TH_SECONDARY));
    s_state[i] = label_create(parent, &inter_20, theme(TH_SECONDARY));
  }
  s_info = label_create(parent, &inter_20, theme(TH_SECONDARY));
}

void panel_update(const app_state_t *a)
{
  static const text_id_t NAME[R32_CHANNELS] = {T_ENGINE, T_CLUSTER, T_DSG};
  static const text_id_t LOG[] = {[LOG_NO_CARD] = T_NO_CARD, [LOG_REC] = T_LOGGING, [LOG_FULL] = T_CARD_FULL, [LOG_FAILED] = T_CARD_ERROR};
  const lang_t l = s_set->lang;
  int x = 20;
  for (int i = 0; i < R32_CHANNELS; i++)
  {
    const char *state = tr(l, a->up[i] ? T_UP : T_DOWN);
    label_put(s_name[i], tr(l, NAME[i]), &inter_20, x, 468, LEFT);
    x += text_width(tr(l, NAME[i]), &inter_20) + 6;
    label_put(s_state[i], state, &inter_20, x, 468, LEFT);
    x += text_width(state, &inter_20) + 20;
    lv_obj_set_style_text_color(s_state[i], theme(a->up[i] ? TH_ACCENT : TH_WARN), 0);
  }
  char t[80];
  snprintf(t, sizeof(t), "%s%s%s · %s %s", tr(l, LOG[a->log]), a->log == LOG_REC ? " " : "", a->log == LOG_REC ? a->log_file : "",
           tr(l, T_VERSION), app_version());
  label_put(s_info, t, &inter_20, 780, 468, RIGHT);
}
