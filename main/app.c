#include "app.h"
#include "app_main.h"
#include "sim.h"

#include <esp_app_desc.h>
#include <esp_timer.h>

static uint32_t now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

void app_start(void) {}
void app_read(app_state_t *out) { sim_state(out, now_ms()); }
void app_want(uint32_t fields) { (void)fields; }
bool app_scan(void) { return sim_scan(now_ms()); }
bool app_clear(int module) { return sim_clear(module, now_ms()); }
const char *app_version(void) { return esp_app_get_description()->version; }
