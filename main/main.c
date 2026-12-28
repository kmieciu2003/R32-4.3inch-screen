#include "app_main.h"
#include "board.h"
#include "sim.h"
#include "ui.h"

#include <esp_heap_caps.h>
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

static settings_t s_settings;
static uint32_t s_frames;
static int64_t s_frame_from, s_frame_max;

static int64_t s_save_at;  // 0 - nie ma czego zapisać

static void settings_changed(const settings_t *s)
{
  (void)s;
  s_save_at = esp_timer_get_time() + 1000000;  // seria zmian to jeden zapis
}

static void on_frame(lv_event_t *e)
{
  if (lv_event_get_code(e) == LV_EVENT_RENDER_START)
  {
    s_frame_from = esp_timer_get_time();
    return;
  }
  s_frames++;
  s_frame_max = LV_MAX(s_frame_max, esp_timer_get_time() - s_frame_from);
}

static void on_tick(lv_timer_t *t)
{
  (void)t;
  ui_tick();
  if (s_save_at != 0 && esp_timer_get_time() >= s_save_at)
  {
    s_save_at = 0;
    settings_save(&s_settings);
  }
}

static void on_report(lv_timer_t *t)
{
  static uint32_t last;
  (void)t;
  ESP_LOGI(TAG, "klatki/5 s: %u (najdłuższa %u ms), wolne: wewn. %u kB (najmniej %u), PSRAM %u kB", (unsigned)(s_frames - last), (unsigned)(s_frame_max / 1000),
           (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
           (unsigned)(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024),
           (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
  last = s_frames;
  s_frame_max = 0;
}

#if R32_SIM
// Udawana przeszłość: wykres pełny od razu, a nie po 10 minutach.
static void past(void)
{
  static app_state_t a;
  const uint32_t now = app_now() + 2 * SIM_PERIOD_MS;
  for (uint32_t i = HISTORY_LEN - 1; i > 0; i--)
  {
    sim_state(&a, now - i * HISTORY_STEP_MS);
    history_push(&ui_history()->slow, &a.car, a.now);
  }
}
#endif

void app_main(void)
{
#if R32_SIM
  past();
#endif
  settings_load(&s_settings);
  board_init();
  app_start();  // po board_init: GPIO19/20 muszą być już przełączone na CAN
  lvgl_start();
  lvgl_port_lock(0);
  lv_display_add_event_cb(lv_display_get_default(), on_frame, LV_EVENT_RENDER_READY, NULL);
  lv_display_add_event_cb(lv_display_get_default(), on_frame, LV_EVENT_RENDER_START, NULL);
  ui_create(&s_settings, settings_changed);
  lv_refr_now(NULL);
  lv_timer_create(on_tick, 50, NULL);
  lv_timer_create(on_report, 5000, NULL);
  lvgl_port_unlock();
  ESP_LOGI(TAG, "ekran po %lld ms od startu programu", esp_timer_get_time() / 1000);
}
