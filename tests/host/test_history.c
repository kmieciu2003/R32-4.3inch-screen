#include "check.h"
#include "history.h"

#include <math.h>
#include <string.h>

static history_t s_h;
static car_t s_c;
static void clear(void) { memset(&s_h, 0, sizeof(s_h)); memset(&s_c, 0, sizeof(s_c)); }
#define LAST (HISTORY_LEN - 1)

static void one_sample_per_second_newest_last(void)
{
  clear();
  int added = 0;
  for (uint32_t t = 0xFFFFFF00u; t != 0xFFFFFF00u + 3000; t += 50)  // przez przewinięcie zegara
  {
    car_set(&s_c, F_RPM, (float)(t - 0xFFFFFF00u), t);
    added += history_tick(&s_h, &s_c, t) & HISTORY_SLOW;
  }
  CHECK(added == 3);
  CHECK(history_at(&s_h, P_RPM, 0, LAST) == 2000 && history_at(&s_h, P_RPM, 0, LAST - 1) == 1000 && history_at(&s_h, P_RPM, 0, LAST - 2) == 0);
  CHECK(isnan(history_at(&s_h, P_RPM, 0, LAST - 3)) && isnan(history_at(&s_h, P_RPM, 0, 0)));
}
static void the_oldest_falls_out(void)
{
  clear();
  for (int i = 0; i < HISTORY_LEN + 5; i++) { car_set(&s_c, F_OIL, (float)i, i); history_push(&s_h.slow, &s_c, i); }
  CHECK(history_at(&s_h, P_OIL, 0, 0) == 5 && history_at(&s_h, P_OIL, 0, LAST) == HISTORY_LEN + 4);
}
static void missing_data_is_a_gap(void)
{
  clear();
  car_set(&s_c, F_OIL, 90, 0);
  history_push(&s_h.slow, &s_c, 5000);
  history_push(&s_h.slow, &s_c, 5001);  // za stara
  car_set(&s_c, F_OIL, 91, 6000);
  history_push(&s_h.slow, &s_c, 6000);
  CHECK(history_at(&s_h, P_OIL, 0, LAST - 2) == 90 && isnan(history_at(&s_h, P_OIL, 0, LAST - 1)) && history_at(&s_h, P_OIL, 0, LAST) == 91);
  CHECK(isnan(history_at(&s_h, P_DSG, 0, LAST)));
}
static void a_stall_does_not_squeeze_time(void)
{
  clear();
  car_set(&s_c, F_OIL, 80, 0);
  history_tick(&s_h, &s_c, 0);
  car_set(&s_c, F_OIL, 85, 3100);
  CHECK((history_tick(&s_h, &s_c, 3100) & HISTORY_SLOW) && !(history_tick(&s_h, &s_c, 3900) & HISTORY_SLOW) && (history_tick(&s_h, &s_c, 4000) & HISTORY_SLOW));
  CHECK(history_at(&s_h, P_OIL, 0, LAST - 4) == 80 && isnan(history_at(&s_h, P_OIL, 0, LAST - 5)));
}
static void all_numbers_are_collected(void)
{
  clear();
  for (int f = 0; f < F_COUNT; f++) car_set(&s_c, f, 50, 0);
  history_push(&s_h.slow, &s_c, 0);
  for (param_t p = 0; p < P_COUNT; p++)
  {
    CHECK(param_charted(p) == !isnan(history_at(&s_h, p, 0, LAST)));
    if (param_charted(p)) CHECK((history_fields() & param_fields(p)) == param_fields(p));
    if (param_numeric(p)) CHECK(PARAMS[p].chart_max > PARAMS[p].chart_min);
  }
  CHECK(!(history_fields() & (1u << F_BRAKE)));  // hamulec zwalniałby odczyt obrotów
}
static void the_short_periods_have_dense_samples(void)
{
  clear();
  int fast = 0;
  for (uint32_t t = 0; t <= 130000; t += 50)
  {
    car_set(&s_c, F_RPM, (float)t, t);
    fast += (history_tick(&s_h, &s_c, t) & HISTORY_FAST) != 0;
  }
  CHECK(fast == 651);
  for (int z = 0; z < ZOOMS; z++)
  {
    CHECK(ZOOM[z].n <= HISTORY_LEN && ZOOM[z].seconds * 1000 == ZOOM[z].n * (ZOOM[z].fast ? HISTORY_FAST_MS : HISTORY_STEP_MS));
    CHECK(z == 0 || ZOOM[z].seconds < ZOOM[z - 1].seconds);
    CHECK(history_at(&s_h, P_RPM, z, ZOOM[z].n - 1) == 130000);  // koniec to zawsze teraz
  }
  CHECK(ZOOM[0].seconds == 600 && ZOOM[ZOOMS - 1].seconds == 30);
  CHECK(history_at(&s_h, P_RPM, ZOOMS - 1, 0) == 130000 - 149 * 200);
}
int main(void)
{
  RUN(the_short_periods_have_dense_samples);
  RUN(one_sample_per_second_newest_last);
  RUN(the_oldest_falls_out);
  RUN(missing_data_is_a_gap);
  RUN(a_stall_does_not_squeeze_time);
  RUN(all_numbers_are_collected);
  printf("%d failed\n", s_failed);
  return s_failed != 0;
}
