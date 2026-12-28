#pragma once
#include <stdbool.h>
#include <stdint.h>

// Kody błędów z odpowiedzi KWP 58. sae = false: numery VAG (18 02 FF 00, większość modułów);
// sae = true: kod OBD-II w dwóch bajtach (18 00 FF 00, silnik R32).
typedef struct { uint16_t code; uint8_t status; bool sae; } dtc_t;

int dtc_parse(const uint8_t *resp, int len, bool sae, dtc_t *out, int max);  // liczba kodów, < 0: zła odpowiedź

// num: numer jak w VCDS (5 cyfr), a gdy go nie ma - kod OBD-II; pcode: odpowiednik OBD-II albo "".
void dtc_text(const dtc_t *d, char num[8], char pcode[8]);
bool dtc_active(const dtc_t *d);  // bity 5-6 statusu (ISO 14230); nieporównane z VCDS
