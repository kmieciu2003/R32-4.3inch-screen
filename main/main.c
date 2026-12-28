#include "board.h"

#include <esp_log.h>
#include <esp_lvgl_port.h>
#include <esp_timer.h>

static const char *TAG = "main";

static void lvgl_start(void)
{
  const lvgl_port_cfg_t port = {
      .task_priority = 4, .task_stack = 10240, .task_affinity = 1, .task_max_sleep_ms = 500,
      .task_stack_caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_DEFAULT, .timer_period_ms = 5,
  };
  ESP_ERROR_CHECK(lvgl_port_init(&port));
  // LVGL rysuje wprost w dwóch buforach panelu, zamiana przy VSYNC - bez rozrywania obrazu.
  const lvgl_port_display_cfg_t disp = {
      .panel_handle = board_panel(), .buffer_size = BOARD_W * BOARD_H, .double_buffer = true,
      .hres = BOARD_W, .vres = BOARD_H, .color_format = LV_COLOR_FORMAT_RGB565, .flags = {.direct_mode = true},
  };
  const lvgl_port_display_rgb_cfg_t rgb = {.flags = {.bb_mode = true, .avoid_tearing = true}};
  lv_display_t *d = lvgl_port_add_disp_rgb(&disp, &rgb);
  configASSERT(d != NULL);
  if (board_touch() != NULL)
  {
    const lvgl_port_touch_cfg_t touch = {.disp = d, .handle = board_touch()};
    configASSERT(lvgl_port_add_touch(&touch) != NULL);
  }
}

static lv_obj_t *s_dot;
static void on_press(lv_event_t *e)
{
  lv_point_t p;
  lv_indev_get_point(lv_event_get_indev(e), &p);
  lv_obj_set_pos(s_dot, p.x - 20, p.y - 20);
  if (lv_event_get_code(e) == LV_EVENT_PRESSED) ESP_LOGI(TAG, "dotyk %d %d", (int)p.x, (int)p.y);
}

static void box(int x, int y, int w, int h, uint32_t color, int border)
{
  lv_obj_t *o = lv_obj_create(lv_screen_active());
  lv_obj_remove_style_all(o);
  lv_obj_set_clickable(o, false);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_bg_opa(o, border ? LV_OPA_TRANSP : LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(o, lv_color_hex(color), 0);
  lv_obj_set_style_border_width(o, border, 0);
  lv_obj_set_style_border_color(o, lv_color_hex(color), 0);
}

void app_main(void)
{
  board_init();
  lvgl_start();
  lvgl_port_lock(0);
  lv_obj_t *scr = lv_screen_active();
  lv_obj_set_style_bg_color(scr, lv_color_hex(0x05070a), 0);
  box(0, 0, 267, 480, 0xff0000, 0);
  box(267, 0, 266, 480, 0x00ff00, 0);
  box(533, 0, 267, 480, 0x0000ff, 0);
  box(0, 0, 800, 480, 0xffffff, 3);  // ramka na samym brzegu: widać każde przesunięcie obrazu
  s_dot = lv_obj_create(scr);
  lv_obj_remove_style_all(s_dot);
  lv_obj_set_clickable(s_dot, false);
  lv_obj_set_size(s_dot, 40, 40);
  lv_obj_set_style_radius(s_dot, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(s_dot, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(s_dot, lv_color_white(), 0);
  lv_obj_set_pos(s_dot, 380, 220);
  lv_obj_add_event_cb(scr, on_press, LV_EVENT_PRESSED, NULL);
  lv_obj_add_event_cb(scr, on_press, LV_EVENT_PRESSING, NULL);
  lvgl_port_unlock();
  ESP_LOGI(TAG, "obraz po %lld ms od startu programu", esp_timer_get_time() / 1000);
}
