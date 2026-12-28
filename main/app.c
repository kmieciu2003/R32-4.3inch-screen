#include "app_main.h"
#include "sim.h"

#include <esp_app_desc.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <stdatomic.h>
#include <string.h>

static SemaphoreHandle_t s_lock;
static app_state_t s_state;
static atomic_uint s_want;
static atomic_bool s_log_all;
static log_state_t s_log;
static char s_log_file[13];

uint32_t app_now(void) { return (uint32_t)(esp_timer_get_time() / 1000); }
const char *app_version(void) { return esp_app_get_description()->version; }
void app_want(uint32_t fields) { s_want = fields; }

void app_put_log(log_state_t state, const char *file)
{
  xSemaphoreTake(s_lock, portMAX_DELAY);
  s_log = state;
  strlcpy(s_log_file, file, sizeof(s_log_file));
  xSemaphoreGive(s_lock);
  s_log_all = state == LOG_REC;
}

// Wołać pod blokadą.
static void copy(app_state_t *out)
{
  *out = s_state;
  out->log = s_log;
  memcpy(out->log_file, s_log_file, sizeof(s_log_file));
}

#if R32_SIM
void app_read(app_state_t *out)
{
  xSemaphoreTake(s_lock, portMAX_DELAY);
  sim_state(&s_state, app_now());
  copy(out);
  xSemaphoreGive(s_lock);
}

static bool locked(bool scan, int module)
{
  xSemaphoreTake(s_lock, portMAX_DELAY);
  const bool ok = scan ? sim_scan(app_now()) : sim_clear(module, app_now());
  xSemaphoreGive(s_lock);
  return ok;
}
bool app_scan(void) { return locked(true, 0); }
bool app_clear(int module) { return locked(false, module); }
bool app_haldex(void)
{
  xSemaphoreTake(s_lock, portMAX_DELAY);
  const bool ok = sim_haldex(app_now());
  xSemaphoreGive(s_lock);
  return ok;
}
bool app_take_raw(r32_raw_t *raw) { (void)raw; return false; }
unsigned app_raw_lost(void) { return 0; }
#else
static atomic_bool s_scan, s_haldex;
static atomic_int s_clear = -1;
#define RAW_QUEUE 128  // kilka sekund odczytów, gdy karta się zatnie
static QueueHandle_t s_raw;
static atomic_uint s_raw_lost;

void app_put_raw(const r32_raw_t *raw)
{
  if (s_log_all && xQueueSend(s_raw, raw, 0) != pdTRUE)
  {
    s_raw_lost++;
  }
}

bool app_take_raw(r32_raw_t *raw) { return xQueueReceive(s_raw, raw, 0) == pdTRUE; }
unsigned app_raw_lost(void) { return s_raw_lost; }

void app_read(app_state_t *out)
{
  xSemaphoreTake(s_lock, portMAX_DELAY);
  copy(out);
  xSemaphoreGive(s_lock);
  out->now = app_now();
}

bool app_scan(void)
{
  s_scan = true;
  return true;
}

bool app_clear(int module)
{
  s_clear = module;
  return true;
}

bool app_haldex(void)
{
  s_haldex = true;
  return true;
}

bool app_take_haldex(void) { return atomic_exchange(&s_haldex, false); }
bool app_take_scan(void) { return atomic_exchange(&s_scan, false); }
int app_take_clear(void) { return atomic_exchange(&s_clear, -1); }

void app_put_value(r32_field_t f, float v)
{
  xSemaphoreTake(s_lock, portMAX_DELAY);
  car_set(&s_state.car, f, v, app_now());
  xSemaphoreGive(s_lock);
}

void app_put_status(const bool up[R32_CHANNELS], const scan_result_t *scan)
{
  xSemaphoreTake(s_lock, portMAX_DELAY);
  for (int i = 0; i < R32_CHANNELS; i++)
  {
    s_state.up[i] = up[i];
  }
  s_state.scan = *scan;
  xSemaphoreGive(s_lock);
}

void app_get_want(uint32_t *fields, bool *log_all)
{
  *fields = s_want;
  *log_all = s_log_all;
}
#endif

void app_start(void)
{
  s_lock = xSemaphoreCreateMutex();
  configASSERT(s_lock != NULL);
#if !R32_SIM
  s_raw = xQueueCreate(RAW_QUEUE, sizeof(r32_raw_t));
  configASSERT(s_raw != NULL);
  can_task_start();
#endif
  log_task_start();
}
