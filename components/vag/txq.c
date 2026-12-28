#include "txq.h"

#include <string.h>

void txq_clear(txq_t *q) { memset(q, 0, sizeof(*q)); }

bool txq_room(const txq_t *q) { return q->n < TXQ_MAX; }

bool txq_put(txq_t *q, const tp20_frame_t *f, uint32_t now)
{
  if (!txq_room(q))
  {
    return false;
  }
  if (q->n == 0)
  {
    q->since = now;
  }
  q->f[q->n++] = *f;
  return true;
}

bool txq_next(txq_t *q, uint32_t now, tp20_frame_t *out)
{
  if (q->n == 0 || q->flying || (q->tried && q->tried_at == now))
  {
    return false;
  }
  q->flying = q->tried = true;
  q->tried_at = now;
  *out = q->f[0];
  return true;
}

void txq_done(txq_t *q, bool sent, uint32_t now)
{
  if (!q->flying)
  {
    return;
  }
  q->flying = false;
  if (sent)
  {
    memmove(&q->f[0], &q->f[1], sizeof(q->f[0]) * --q->n);
    q->tried = false;
    q->since = now;
  }
}

bool txq_dead(const txq_t *q, uint32_t now) { return q->n > 0 && now - q->since > TXQ_DEAD_MS; }
