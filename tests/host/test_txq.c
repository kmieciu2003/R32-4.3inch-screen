#include "check.h"
#include "txq.h"

static txq_t q;
static tp20_frame_t f;
static tp20_frame_t frame(uint32_t id) { return (tp20_frame_t){.id = id, .len = 1}; }
static void put(uint32_t id, uint32_t now) { const tp20_frame_t x = frame(id); CHECK(txq_put(&q, &x, now)); }

static void one_frame_flies_at_a_time(void)
{
  txq_clear(&q);
  put(1, 0); put(2, 0);
  CHECK(txq_next(&q, 0, &f) && f.id == 1 && !txq_next(&q, 1, &f));
  txq_done(&q, true, 2);
  CHECK(txq_next(&q, 2, &f) && f.id == 2);
  txq_done(&q, true, 3);
  CHECK(!txq_next(&q, 4, &f) && !txq_dead(&q, 9999));
}
static void a_failed_frame_is_sent_again(void)
{
  txq_clear(&q);
  put(1, 0); put(2, 0);
  CHECK(txq_next(&q, 0, &f));
  txq_done(&q, false, 0);
  CHECK(!txq_next(&q, 0, &f));  // nie częściej niż co 1 ms
  CHECK(txq_next(&q, 1, &f) && f.id == 1);
}
static void a_stuck_frame_means_a_dead_link(void)
{
  txq_clear(&q);
  put(1, 1000);
  CHECK(txq_next(&q, 1000, &f) && !txq_dead(&q, 1150) && txq_dead(&q, 1151));
  txq_clear(&q);
  CHECK(!txq_dead(&q, 5000) && !txq_next(&q, 5000, &f));
  put(1, 0); put(2, 0);
  txq_next(&q, 100, &f);
  txq_done(&q, true, 100);
  CHECK(!txq_dead(&q, 240));  // następna liczy się od swojej kolejki
}
static void a_full_queue_refuses(void)
{
  txq_clear(&q);
  for (int i = 0; i < TXQ_MAX; i++) { CHECK(txq_room(&q)); put(i, 0); }
  const tp20_frame_t x = frame(9);
  CHECK(!txq_room(&q) && !txq_put(&q, &x, 0));
}
int main(void)
{
  RUN(one_frame_flies_at_a_time);
  RUN(a_failed_frame_is_sent_again);
  RUN(a_stuck_frame_means_a_dead_link);
  RUN(a_full_queue_refuses);
  printf("%d failed\n", s_failed);
  return s_failed != 0;
}
