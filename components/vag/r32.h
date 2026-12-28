// Based on nDash, Copyright (c) 2026 Light-r4y, MIT License
#pragma once
#include "kwp.h"
#include "tp20.h"

// Golf Mk5 R32 (2008, PQ35) przez gniazdo OBD: trzy kanały TP 2.0 - silnik 0x01, zegary 0x07, DSG 0x02.
// Każdy z sesją KWP 10 89, potem bloki pomiarowe 21 gg. Mapa pól sprawdzona w aucie (projekt PiCAN).
// Czytane są tylko grupy potrzebne na ekranie (albo wszystkie, gdy trwa log); obroty i prędkość zawsze.
//
// Bez RTOS: właściciel podaje odebrane ramki (r32_rx), wysyła to, co odda r32_poll (wołać, aż zwróci
// false), a wartości dostaje przez funkcję zwrotną. Czas: milisekundy jednego zegara, może się przewinąć.

typedef enum { F_RPM, F_SPEED, F_COOLANT, F_VOLT, F_INTAKE, F_LOAD, F_BRAKE, F_OIL, F_OUTSIDE, F_DSG, F_LEVER, F_GEAR, F_GEAR_REQ,
  F_MAF, F_INJ, F_TRIM1, F_TRIM2,  // g/s, ms, % korekty mieszanki obu rzędów
  F_SLIP,  // obr/min: silnik minus wałek załączonego biegu, z jednej odpowiedzi DSG
  // Tylko do logu (w aucie jeszcze niepotwierdzone poza temperaturami i obrotami wałków):
  F_GEAR_NEXT, F_DSG2, F_DSG3, F_SHAFT1, F_SHAFT2, F_THROTTLE, F_IGN, F_EGT1, F_EGT2, F_BARO, F_TANK, F_COUNT } r32_field_t;
enum { LEVER_P, LEVER_R, LEVER_N, LEVER_D, LEVER_S, LEVER_M };  // F_LEVER; "TT" (Tiptronic) = LEVER_M

// F_GEAR (załączony), F_GEAR_REQ (zadany, wyprzedza załączenie o 0,5-2,5 s): 1..6, 0 = P/N, -1 = R
typedef void (*r32_value_fn)(void *ctx, r32_field_t f, float v);

// Każda przyjęta odpowiedź bloku pomiarowego, bez przeliczania (surowy log).
#define RAW_BYTES 24  // 8 pól po 3 bajty: wzór, a, b
typedef struct { uint32_t t; uint8_t ch, group, len, d[RAW_BYTES]; } r32_raw_t;
typedef void (*r32_raw_fn)(void *ctx, const r32_raw_t *raw);

enum { R32_ENGINE, R32_CLUSTER, R32_DSG, R32_CHANNELS };
#define RAW_HALDEX R32_CHANNELS  // r32_raw_t.ch z jednorazowego odczytu (scan.h)

typedef struct {
  tp20_t tp;
  bool wanted;
  bool active;           // otwarty albo w trakcie otwierania
  bool session;          // 10 89 przyjęte
  uint8_t service;       // zapytania w drodze (0 - brak)
  uint8_t group;
  bool asked;            // w drodze jest zapytanie z r32_engine_ask
  uint32_t next_at;      // wcześniej bez zapytań
  uint32_t retry_at;     // wcześniej bez ponownego otwierania
  uint8_t busy;
  uint32_t turn;         // które zapytanie w kolejności
  uint32_t reads;
  uint32_t errors;
  const char *error;     // ostatni błąd, do logu
} r32_chan_t;

typedef enum { ASK_NONE, ASK_PENDING, ASK_DONE, ASK_FAILED } r32_ask_t;

typedef struct {
  r32_chan_t ch[R32_CHANNELS];
  r32_value_fn cb;
  r32_raw_fn raw;  // NULL - bez surowych; ustawić po r32_init
  void *ctx;
  uint32_t visible;
  bool log_all, paused;
  float rpm, speed;
  bool has_speed, has_rpm;
  uint32_t speed_at, rpm_at;
  char shown[3], target[3];
  int gear_hold;
  float gear;            // ostatni podany F_GEAR; 0 - żaden
  r32_ask_t ask;
  bool ask_timed;
  uint32_t ask_deadline;
  uint8_t ask_q[5], ask_n;
  uint8_t ask_resp[TP20_RESPONSE_MAX];
  int ask_len;
} r32_t;

// Oddaje odpowiedź 61 gg do r32_t.raw, jeśli jest ustawione.
void r32_raw(const r32_t *r, uint8_t ch, const uint8_t *resp, int len, uint32_t now);
void r32_init(r32_t *r, r32_value_fn cb, void *ctx);
void r32_want(r32_t *r, uint32_t visible, bool log_all);  // visible: bity 1u << r32_field_t
void r32_pause_aux(r32_t *r, bool on);                    // zamyka zegary i DSG na czas skanu błędów
bool r32_aux_closed(const r32_t *r);

// Zapytanie wstawione w otwarty kanał silnika (silnik nie da drugiego kanału). Odpowiedź „zajęty" jest
// ponawiana, każda inna wraca do pytającego. r32_engine_answer: true raz, gdy gotowe (albo failed).
bool r32_engine_ask(r32_t *r, const uint8_t *q, uint8_t n);
bool r32_engine_answer(r32_t *r, const uint8_t **resp, int *len, bool *failed);

bool r32_speed(const r32_t *r, uint32_t now, uint32_t max_age_ms, float *kmh);
bool r32_up(const r32_t *r, int channel);

void r32_link_down(r32_t *r, uint32_t now);  // CAN nie nadaje: wszystkie kanały od nowa, bez wysyłania
void r32_rx(r32_t *r, const tp20_frame_t *f, uint32_t now);
bool r32_poll(r32_t *r, uint32_t now, tp20_frame_t *out);

// Bieg załączony (ustalone w aucie 2026-11-18): M - DSG 2 [3], jak na FIS; D/S powyżej 8 km/h -
// z przełożenia obroty/prędkość, w trakcie zmiany ostatni pewny; postój - 20 [0] (zadany).
float r32_gear(const char *shown, const char *target, float rpm, float speed, int *hold);
