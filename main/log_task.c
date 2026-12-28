// Based on nDash, Copyright (c) 2026 Light-r4y, MIT License
// Log na microSD: karta wykryta = zapis rusza sam. Najniższy priorytet, więc karta nie wstrzyma ekranu ani CAN.
#include "app_main.h"
#include "board.h"

#include <dirent.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <fcntl.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define ROOT "/sd"
#define PERIOD_MS 50
#define FLUSH_MS 1000
#define SYNC_MS 2000   // zasilanie znika razem z zapłonem
#define SPACE_MS 10000
#define CHECK_MS 2000
#define FIRST_MOUNT_MS 3000
#define RETRY_MS 5000

static const char *TAG = "log";
static int s_fd = -1;
static uint8_t s_buf[4096];
static size_t s_len;
static uint8_t s_counter;
static int64_t s_t0;
static char s_name[13];
static app_state_t s_app;  // duży: nie na stosie

static bool flush(void)
{
  const bool ok = s_len == 0 || write(s_fd, s_buf, s_len) == (ssize_t)s_len;
  s_len = 0;
  return ok;
}

static bool file_open(void)
{
  int next = 1;
  DIR *d = opendir(ROOT);
  if (d == NULL)
  {
    return false;
  }
  for (struct dirent *e; (e = readdir(d)) != NULL;)
  {
    next = log_next_number(next, e->d_name);
  }
  closedir(d);
  if (next < 0)
  {
    ESP_LOGE(TAG, "numery plików się skończyły");
    return false;
  }
  char path[24], info[32];
  snprintf(s_name, sizeof(s_name), "r32_%04d.mlg", next % 10000);
  snprintf(path, sizeof(path), ROOT "/%s", s_name);
  snprintf(info, sizeof(info), "R32 %s", app_version());
  s_fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
  if (s_fd < 0)
  {
    return false;
  }
  s_len = mlg_build_header(s_buf, sizeof(s_buf), LOG_FIELDS, LOG_N, info, 0);
  s_counter = 0;
  s_t0 = esp_timer_get_time();
  return flush() && fsync(s_fd) == 0;
}

static void file_close(void)
{
  if (s_fd >= 0)
  {
    flush();
    fsync(s_fd);
    close(s_fd);
    s_fd = -1;
  }
}

static bool record(uint32_t now)
{
  static uint32_t flushed, synced;
  float v[LOG_N];
  app_read(&s_app);
  log_row(&s_app.car, s_app.up, s_app.now, v);
  s_len += mlg_build_record(s_buf + s_len, sizeof(s_buf) - s_len, s_counter++, (uint64_t)(esp_timer_get_time() - s_t0), v, LOG_N);
  if (now - flushed >= FLUSH_MS || s_len + mlg_record_size(LOG_N) > sizeof(s_buf))
  {
    flushed = now;
    if (!flush())
    {
      return false;
    }
  }
  if (now - synced >= SYNC_MS)
  {
    synced = now;
    return fsync(s_fd) == 0;
  }
  return true;
}

static uint64_t free_kb(void)
{
  uint64_t total, left;
  return board_sd_space(&total, &left) == ESP_OK ? left : 0;
}

static void log_task(void *arg)
{
  (void)arg;
  log_logic_t logic = {0};
  bool card = false, ok = true;
  uint64_t space = 0;
  vTaskDelay(pdMS_TO_TICKS(FIRST_MOUNT_MS));
  esp_log_level_set("vfs_fat_sdmmc", ESP_LOG_NONE);  // inaczej każda próba bez karty jest w logu
  esp_log_level_set("sdmmc_sd", ESP_LOG_NONE);
  uint32_t retry_at = app_now(), check_at = 0, space_at = 0;
  TickType_t last = xTaskGetTickCount();
  while (1)
  {
    if (xTaskDelayUntil(&last, pdMS_TO_TICKS(PERIOD_MS)) == pdFALSE)
    {
      last = xTaskGetTickCount();  // karta wstrzymała poprzedni obieg: bez nadrabiania serią równych rekordów
    }
    const uint32_t now = app_now();
    if (!card && (int32_t)(now - retry_at) >= 0)
    {
      card = board_sd_mount(ROOT) == ESP_OK;
      retry_at = app_now() + RETRY_MS;
      space_at = check_at = now;
    }
    if (card && (int32_t)(now - space_at) >= 0)
    {
      space = free_kb();
      space_at = now + SPACE_MS;
    }
    if (card && (!ok || (int32_t)(now - check_at) >= 0))
    {
      check_at = now + CHECK_MS;
      card = board_sd_present();
    }

    const log_state_t before = logic.state;
    log_act_t act = log_step(&logic, card, ok, space);
    ok = true;
    if (act == LOG_START && !file_open())
    {
      ok = false;
      act = LOG_KEEP;  // następny obieg zakończy ten log jako błąd albo brak karty
    }
    if (act == LOG_STOP)
    {
      file_close();
    }
    if (!card)
    {
      board_sd_unmount();
    }
    if (logic.state != before)
    {
      static const char *const NAME[] = {"brak karty", "zapis", "karta pełna", "błąd karty"};
      ESP_LOGI(TAG, "%s %s", NAME[logic.state], logic.state == LOG_REC ? s_name : "");
    }
    app_put_log(logic.state, s_name);
    if (logic.rec && ok)
    {
      ok = record(now);
    }
  }
}

void log_task_start(void) { configASSERT(xTaskCreatePinnedToCore(log_task, "log", 6144, NULL, 1, NULL, 0) == pdPASS); }
