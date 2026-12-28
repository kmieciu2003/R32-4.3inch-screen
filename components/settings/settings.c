#include "settings.h"

#include <esp_log.h>
#include <nvs.h>
#include <nvs_flash.h>

#define VERSION 1  // zwiększyć przy każdej zmianie settings_t albo kolejności param_t

typedef struct { uint8_t version; settings_t s; } blob_t;
static const char *TAG = "settings";

static bool ready(void)
{
  static bool done;
  if (!done)
  {
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
      nvs_flash_erase();
      err = nvs_flash_init();
    }
    done = err == ESP_OK;
    if (!done)
    {
      ESP_LOGE(TAG, "NVS: %s", esp_err_to_name(err));
    }
  }
  return done;
}

void settings_load(settings_t *out)
{
  *out = SETTINGS_DEFAULT;
  nvs_handle_t h;
  if (!ready() || nvs_open("r32", NVS_READONLY, &h) != ESP_OK)
  {
    return;
  }
  blob_t b;
  size_t len = sizeof(b);
  if (nvs_get_blob(h, "ui", &b, &len) == ESP_OK && len == sizeof(b) && b.version == VERSION && settings_valid(&b.s))
  {
    *out = b.s;
  }
  nvs_close(h);
}

void settings_save(const settings_t *s)
{
  const blob_t b = {.version = VERSION, .s = *s};
  nvs_handle_t h;
  if (!ready() || nvs_open("r32", NVS_READWRITE, &h) != ESP_OK)
  {
    return;
  }
  esp_err_t err = nvs_set_blob(h, "ui", &b, sizeof(b));
  if (err == ESP_OK)
  {
    err = nvs_commit(h);
  }
  nvs_close(h);
  if (err != ESP_OK)
  {
    ESP_LOGE(TAG, "zapis: %s", esp_err_to_name(err));
  }
}
