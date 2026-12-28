#pragma once
#include "app.h"

// Stan na biurko, bez auta. now == 0: wartości z makiety; dalej obroty, prędkość i bieg się zmieniają.
#define SIM_PERIOD_MS 600000
void sim_state(app_state_t *out, uint32_t now);

// Udawany odczyt i kasowanie: moduł co 300 ms, błędy z makiety. KSG odmawia kasowania.
bool sim_scan(uint32_t now);
bool sim_clear(int module, uint32_t now);
bool sim_haldex(uint32_t now);
