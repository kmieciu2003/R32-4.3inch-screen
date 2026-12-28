#include "choice.h"
#include "picker.h"
#include "theme.h"
#include "widgets.h"

static void (*s_open)(param_t);
static void (*s_done)(void);

static void on_item(lv_event_t *e) { s_open((param_t)(intptr_t)lv_event_get_user_data(e)); }
static void on_done(lv_event_t *e) { (void)e; s_done(); }

void choice_create(lv_obj_t *parent, const settings_t *s, int page, void (*open)(param_t), void (*done)(void), void (*on_page)(int))
{
  s_open = open;
  s_done = done;
  label_put(label_create(parent, &inter_24, theme(TH_TEXT)), tr(s->lang, T_CHOICE), &inter_24, 16, 32, LEFT);
  const int per = picker_per_page(P_COUNT), first = page * per;
  for (int p = first; p < P_COUNT && p < first + per; p++)
  {
    const bool on = settings_offered(s, p);
    lv_obj_t *b = picker_cell(parent, p - first, on);
    lv_obj_add_event_cb(b, on_item, LV_EVENT_CLICKED, (void *)(intptr_t)p);
    lv_obj_set_style_text_color(picker_name(b, p, s->lang), theme(on ? TH_TEXT : TH_SECONDARY), 0);
    label_put(label_create(b, &inter_24, theme(on ? TH_ACCENT : TH_SECONDARY)), tr(s->lang, on ? T_ON : T_OFF), &inter_24, 14,
              PICKER_CELL_H - 24, LEFT);
  }
  picker_last(parent, tr(s->lang, T_DONE), on_done, P_COUNT, page, on_page);
}
