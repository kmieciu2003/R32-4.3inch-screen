#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "text.h"

// Opisy kodów (numer jak w VCDS): tylko sprawdzone na Ross-Tech Wiki albo standardowe OBD-II, przeniesione
// z PiCAN (ui/vag/opisy.py). Pełna baza VAG nie jest publiczna. Dopisywać kody, które wystąpią w aucie.
const char *dtc_description(lang_t l, const char *num);  // NULL: brak opisu
const char *dtc_known(int i);                            // i-ty opisany numer, NULL za ostatnim

// Kody ukrywane. 0x20 01495/01499: światła drogowe LED, Bordnetz widzi „przepaloną żarówkę".
bool dtc_ignored(uint8_t addr, const char *num);
