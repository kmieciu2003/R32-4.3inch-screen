#pragma once
#include "car.h"
#include "log_logic.h"
#include "scan.h"

// To, co ekran wie o reszcie programu. Wykonanie: main/app.c (auto albo symulacja), w testach tests/ui/main.c.
typedef struct {
  car_t car;
  uint32_t now;
  bool up[R32_CHANNELS];  // silnik, zegary, DSG
  bool sim;
  scan_result_t scan;
  log_state_t log;
  char log_file[13];
} app_state_t;

void app_read(app_state_t *out);  // kopia pod blokadą
void app_want(uint32_t fields);   // pola widoczne na stronie: bity 1u << r32_field_t
bool app_scan(void);
bool app_clear(int module);       // indeks w SCAN_ADDR
bool app_haldex(void);            // jednorazowy odczyt danych, wynik w scan.data
const char *app_version(void);
