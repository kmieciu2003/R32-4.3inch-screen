#pragma once
#include "dtc.h"
#include "r32.h"

// Odczyt i kasowanie pamięci błędów, moduł po module, obok bieżącego odczytu silnika.
// Na ten czas kanały zegarów i DSG są zamknięte (te moduły przyjmują jeden kanał).
//
// ABS: sesja diagnostyczna wyłącza ABS/ESP, dopóki trwa. Kanał do ABS otwiera się tylko przy świeżej
// prędkości <= 2 km/h i jest zamykany natychmiast, gdy auto ruszy albo prędkość przestanie przychodzić.

#define SCAN_MODULES 18
#define SCAN_CODES 24

extern const uint8_t SCAN_ADDR[SCAN_MODULES];

typedef enum { SCAN_NONE, SCAN_WAIT, SCAN_OK, SCAN_SILENT, SCAN_ERROR, SCAN_SKIPPED } scan_state_t;

typedef struct {
  scan_state_t state;
  bool clear_failed;  // ostatnie kasowanie się nie udało; kody są sprzed niego albo odczytane po nim
  int n;
  dtc_t code[SCAN_CODES];
} scan_module_t;

typedef struct {
  bool busy, clearing;
  bool reading;       // jednorazowy odczyt danych Haldexa
  scan_state_t data;  // jego wynik; SCAN_SKIPPED: auto ruszyło albo brak prędkości
  int group, groups;  // bieżąca grupa i ile odpowiedziało
  int current;
  scan_module_t m[SCAN_MODULES];
} scan_result_t;

typedef enum { PH_IDLE, PH_PAUSE, PH_BEGIN, PH_OPEN, PH_TALK, PH_REOPEN, PH_CLOSE } scan_phase_t;
typedef enum { ST_SESSION, ST_CLEAR, ST_READ, ST_READ_SAE, ST_DATA } scan_stage_t;

typedef struct {
  r32_t *r;
  tp20_t tp;
  scan_result_t res;
  scan_module_t before;  // stan modułu sprzed kasowania
  scan_phase_t phase;
  scan_stage_t stage;
  bool timed, reopened, asked, cleared, refused;
  uint32_t at;
  int busy, drops;
} scan_t;

void scan_init(scan_t *s, r32_t *r);
bool scan_start(scan_t *s);             // false, gdy coś trwa
bool scan_clear(scan_t *s, int module);  // indeks w SCAN_ADDR
// Wszystkie bloki pomiarowe Haldexa po kolei (21 01..FF) przez r32_t.raw. Tylko na postoju, jak ABS: nie wiadomo,
// czy sesja diagnostyczna nie wyłącza napędu tylnej osi. Pamięci błędów ani wyniku skanu nie rusza.
bool scan_data(scan_t *s);
void scan_link_down(scan_t *s);          // CAN nie nadaje: bieżący moduł to błąd
void scan_rx(scan_t *s, const tp20_frame_t *f, uint32_t now);
bool scan_poll(scan_t *s, uint32_t now, tp20_frame_t *out);
const scan_result_t *scan_result(const scan_t *s);
