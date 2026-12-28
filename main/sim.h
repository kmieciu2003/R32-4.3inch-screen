#pragma once
#include "app.h"

// Stan na biurko, bez auta. now == 0: wartości z makiety; dalej obroty, prędkość i bieg się zmieniają.
void sim_state(app_state_t *out, uint32_t now);
