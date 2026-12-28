#include "param.h"
#include "panel.h"
#include "theme.h"
#include "widgets.h"

#include <math.h>
#include <stdio.h>

#define VALUE_X 512  // środek liczby między − i +
#define REPEAT_AFTER_MS 500
#define REPEAT_MS 100

static settings_t *s_set;
static param_t s_p;
static void (*s_changed)(void);
static void (*s_done)(void);
static lv_obj_t *s_now, *s_on, *s_off, *s_value[LIMITS], *s_none[LIMITS];
static uint32_t s_next;  // kiedy przytrzymany przycisk zadziała znowu

static void button_state(lv_obj_t *b, bool on)
{
  card_style(b, on);
  lv_obj_set_style_text_color(lv_obj_get_child(b, 0), theme(on ? TH_ACCENT : TH_LABEL), 0);
}

static void show(void)
{
  const bool on = settings_offered(s_set, s_p);
  button_state(s_on, on);
  button_state(s_off, !on);
  for (int k = 0; k < LIMITS && param_numeric(s_p); k++)
  {
    const float v = settings_limit(s_set, s_p, k);
    char t[24] = "—";
    if (!isnan(v))
    {
      snprintf(t, sizeof(t), "%.*f", PARAMS[s_p].dec, (double)v);
    }
    label_put(s_value[k], t, &inter_32, VALUE_X, 46, MIDDLE);
    button_state(s_none[k], isnan(v));
  }
}

static void apply(void)
{
  settings_apply(s_set);
  show();
  s_changed();
}

static void on_done(lv_event_t *e) { (void)e; s_done(); }

static void on_offer(lv_event_t *e)
{
  settings_offer(s_set, s_p, lv_event_get_user_data(e) != NULL);
  apply();
}

static void on_none(lv_event_t *e)
{
  settings_limit_off(s_set, s_p, (limit_t)(intptr_t)lv_event_get_user_data(e));
  apply();
}

static void on_reset(lv_event_t *e)
{
  (void)e;
  settings_limits_reset(s_set, s_p);
  apply();
}

// arg: próg * 2 + (1, gdy w górę)
static void on_step(lv_event_t *e)
{
  const int arg = (int)(intptr_t)lv_event_get_user_data(e);
  const uint32_t now = lv_tick_get();
  if (lv_event_get_code(e) == LV_EVENT_PRESSED)
  {
    s_next = now + REPEAT_AFTER_MS;
  }
  else if ((int32_t)(now - s_next) < 0)
  {
    return;
  }
  else
  {
    s_next = now + REPEAT_MS;
  }
  settings_limit_move(s_set, s_p, (limit_t)(arg / 2), arg % 2 ? 1 : -1);
  apply();
}

static void step_button(lv_obj_t *row, int x, const char *text, int arg)
{
  lv_obj_t *b = panel_button(row, x, 80, text, false, NULL, 0);
  label_put(lv_obj_get_child(b, 0), text, &inter_32, 40, 38, MIDDLE);
  lv_obj_add_event_cb(b, on_step, LV_EVENT_PRESSED, (void *)(intptr_t)arg);
  lv_obj_add_event_cb(b, on_step, LV_EVENT_PRESSING, (void *)(intptr_t)arg);
}

void param_create(lv_obj_t *parent, settings_t *s, param_t p, void (*changed)(void), void (*done)(void))
{
  static const struct { text_id_t name; theme_id_t color; } ROWS[LIMITS] = {
      [LIMIT_COLD] = {T_LIMIT_MIN, TH_COLD}, [LIMIT_WARN] = {T_LIMIT_MAX, TH_WARN}, [LIMIT_CRIT] = {T_LIMIT_ALARM, TH_CRIT}};
  s_set = s;
  s_p = p;
  s_changed = changed;
  s_done = done;
  const lang_t l = s->lang;
  label_put(label_create(parent, &inter_32, theme(TH_TEXT)), tr(l, PARAMS[p].label), &inter_32, 20, 54, LEFT);
  s_now = label_create(parent, &inter_24, theme(TH_SECONDARY));
  lv_obj_t *b = button_create(parent, 608, 14, 180, 54, false);
  lv_obj_add_event_cb(b, on_done, LV_EVENT_CLICKED, NULL);
  label_put(label_create(b, &inter_24, theme(TH_LABEL)), tr(l, T_DONE), &inter_24, 90, 36, MIDDLE);

  lv_obj_t *r = panel_row(parent, 0, tr(l, T_ON_LIST));
  s_on = panel_button(r, 408, 170, tr(l, T_ON), false, on_offer, 1);
  s_off = panel_button(r, 588, 170, tr(l, T_OFF), false, on_offer, 0);
  if (!param_numeric(p))
  {
    label_put(label_create(parent, &inter_20, theme(TH_SECONDARY)), tr(l, T_NO_LIMITS), &inter_20, 30, 190, LEFT);
    show();
    return;
  }
  for (int k = 0; k < LIMITS; k++)
  {
    r = panel_row(parent, 1 + k, tr(l, ROWS[k].name));
    lv_obj_set_style_text_color(lv_obj_get_child(r, 0), theme(ROWS[k].color), 0);
    step_button(r, 340, "-", 2 * k);
    s_value[k] = label_create(r, &inter_32, theme(TH_TEXT));
    step_button(r, 580, "+", 2 * k + 1);
    s_none[k] = panel_button(r, 670, 88, tr(l, T_LIMIT_NONE), false, on_none, k);
  }
  r = panel_row(parent, 4, tr(l, T_LIMITS));
  panel_button(r, 408, 350, tr(l, T_LIMITS_RESET), false, on_reset, 0);
  label_put(label_create(parent, &inter_20, theme(TH_SECONDARY)), tr(l, T_LIMITS_HELP), &inter_20, 20, 471, LEFT);
  show();
}

void param_update(const app_state_t *a)
{
  shown_t v;
  char t[64];
  const lang_t l = s_set->lang;
  car_show(&a->car, s_p, l, a->now, &v);
  snprintf(t, sizeof(t), "%s: %s %s", tr(l, T_NOW), v.text, v.valid ? tr(l, PARAMS[s_p].unit) : "");
  label_put(s_now, t, &inter_24, 590, 54, RIGHT);
}
