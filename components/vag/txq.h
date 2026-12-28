#pragma once
#include "tp20.h"

// Kolejka ramek do wysłania. Sterownik CAN dostaje zawsze jedną: jego własna kolejka oddałaby stare ramki
// dopiero po powrocie łącza, np. otwarcie ABS już w ruchu. Ramka niewysłana przez TXQ_DEAD_MS = łącze nie działa.
#define TXQ_MAX 16
#define TXQ_DEAD_MS 150

typedef struct {
  tp20_frame_t f[TXQ_MAX];
  uint8_t n;
  bool flying, tried;
  uint32_t since, tried_at;
} txq_t;

void txq_clear(txq_t *q);
bool txq_room(const txq_t *q);
bool txq_put(txq_t *q, const tp20_frame_t *f, uint32_t now);
bool txq_next(txq_t *q, uint32_t now, tp20_frame_t *out);  // true: nadać teraz, potem txq_done
void txq_done(txq_t *q, bool sent, uint32_t now);          // sent = false: ta sama ramka jeszcze raz
bool txq_dead(const txq_t *q, uint32_t now);
