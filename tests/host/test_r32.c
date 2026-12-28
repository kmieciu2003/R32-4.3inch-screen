#include "sim_modules.h"

#define BIT(f) (1u << (f))
#define ALL ((1u << F_COUNT) - 1)
static r32_t s_r;

static void reset(uint32_t visible, bool log_all)
{
  sim_reset();
  r32_init(&s_r, on_value, NULL);
  r32_want(&s_r, visible, log_all);
}

static void run(uint32_t ms)
{
  for (const uint32_t end = s_now + ms; s_now != end; s_now++)
  {
    tp20_frame_t f;
    while (arrived(s_now, &f)) r32_rx(&s_r, &f, s_now);
    while (r32_poll(&s_r, s_now, &f)) sent(s_now, &f);
  }
}

static bool val(r32_field_t f, float v) { return s_val[f].n > 0 && fabsf(s_val[f].v - v) < 0.02f; }

static void all_fields_arrive_when_logging(void)
{
  reset(0, true);
  run(5000);
  CHECK(val(F_RPM, 600) && val(F_COOLANT, 79) && val(F_SPEED, 50) && val(F_VOLT, 13.23f) && val(F_INTAKE, 33));
  CHECK(val(F_LOAD, 42) && val(F_BRAKE, 3) && val(F_OIL, 80) && val(F_OUTSIDE, 12) && val(F_DSG, 85));
  CHECK(val(F_LEVER, LEVER_D) && val(F_GEAR, 3));
  CHECK(val(F_MAF, 3.08f) && val(F_INJ, 2.46f) && val(F_TRIM1, -1.5625f) && val(F_TRIM2, -2.34f));
  CHECK(val(F_GEAR_REQ, 3) && val(F_GEAR_NEXT, 4) && val(F_DSG2, 67) && val(F_DSG3, 64) && val(F_SHAFT1, 576) && val(F_SHAFT2, 544));
  CHECK(val(F_THROTTLE, 20) && val(F_IGN, 5.25f) && val(F_EGT1, 220) && val(F_EGT2, 225) && val(F_BARO, 980) && val(F_TANK, 22));
  for (int f = 0; f < F_COUNT; f++) CHECK(s_val[f].n > 0);
}

// W aucie jedno zapytanie do silnika trwa do ok. 110 ms, a wartość starsza niż 5 s jest w logu zerem.
static void every_engine_group_comes_back_in_time_when_logging(void)
{
  reset(0, true);
  run(20000);
  static uint8_t g[5000];
  static const uint8_t ALL_GROUPS[] = {1, 2, 3, 4, 5, 66, 112, 113};
  const int n = requests(0x01, g, NULL, 5000);
  for (unsigned k = 0; k < sizeof(ALL_GROUPS); k++)
  {
    int last = 0, gap = 0;
    for (int i = 0; i < n; i++) if (g[i] == ALL_GROUPS[k]) { gap = i - last > gap ? i - last : gap; last = i; }
    CHECK(gap > 0 && gap <= 32 && (g[last] == ALL_GROUPS[k]));
  }
}

static r32_raw_t s_raw[5000];
static int s_raw_n;
static void on_raw(void *ctx, const r32_raw_t *r) { (void)ctx; if (s_raw_n < 5000) s_raw[s_raw_n++] = *r; }
static void unknown_groups_are_surveyed_for_the_raw_log(void)
{
  reset(0, true);
  s_r.raw = on_raw;
  s_raw_n = 0;
  run(60000);
  CHECK(count_group(1, 20) > 50 && count_group(1, 21) > 50);  // cofanie zapłonu: najczęściej
  static const uint8_t SOME[] = {8, 26, 27, 32, 90, 93, 99, 110, 120, 124};
  for (unsigned i = 0; i < sizeof(SOME); i++) CHECK(count_group(1, SOME[i]) >= 2);
  for (int g = 5; g <= 18; g++) CHECK(count_group(2, (uint8_t)g) >= 2);
  static const uint8_t NEVER[] = {17, 80, 81, 82};  // 17 zerwała połączenie w aucie, reszta to teksty
  for (unsigned i = 0; i < sizeof(NEVER); i++) CHECK(count_group(1, NEVER[i]) == 0);
  bool found = false;
  for (int i = 0; i < s_raw_n; i++)
    found |= s_raw[i].ch == R32_ENGINE && s_raw[i].group == 2 && s_raw[i].len == 12 && s_raw[i].d[9] == 0x19 && s_raw[i].d[10] == 43 && s_raw[i].t > 0;
  CHECK(found && setups(0x01, NULL, 9) == 1 && setups(0x02, NULL, 9) == 1);
  reset((1u << (F_TRIM2 + 1)) - 1, false);
  run(5000);
  CHECK(count_group(1, 20) == 0 && count_group(1, 90) == 0 && count_group(2, 11) == 0);
}

static void groups_only_for_the_log_are_not_read_without_it(void)
{
  uint32_t shown = 0;
  for (int f = 0; f <= F_TRIM2; f++) shown |= BIT(f);
  reset(shown, false);
  run(5000);
  CHECK(count_group(1, 3) == 0 && count_group(1, 112) == 0 && count_group(1, 113) == 0 && count_group(2, 8) == 0);
  CHECK(count_group(1, 2) > 0 && count_group(1, 1) >= 5 * count_group(1, 2));  // obroty bez zmian
}

static void unwanted_channels_are_closed(void)
{
  reset(BIT(F_RPM), false);
  run(3000);
  CHECK(r32_aux_closed(&s_r));
  CHECK(setups(0x02, NULL, 9) == 0 && setups(0x07, NULL, 9) == 0 && setups(0x01, NULL, 9) == 1);
  r32_want(&s_r, BIT(F_OIL) | BIT(F_DSG), false);
  run(2000);
  CHECK(!r32_aux_closed(&s_r) && val(F_OIL, 80) && val(F_DSG, 85));
  r32_want(&s_r, BIT(F_RPM), false);
  run(200);
  CHECK(r32_aux_closed(&s_r) && !sim(0x02)->open && !sim(0x07)->open);
}

static void only_needed_groups_are_read(void)
{
  reset(BIT(F_RPM) | BIT(F_OIL) | BIT(F_DSG), false);
  run(5000);
  CHECK(count_group(1, 4) == 0 && count_group(1, 2) == 0 && count_group(1, 66) == 0);
  CHECK(count_group(1, 5) > 5);
  CHECK(count_group(7, 2) == 0 && count_group(7, 3) >= 12 && count_group(7, 3) <= 17);
  CHECK(count_group(2, 20) == 0 && count_group(2, 19) >= 12 && count_group(2, 19) <= 17);
}

static void rpm_is_read_twice_as_often_as_speed(void)
{
  reset(ALL, false);
  run(5000);
  const int one = count_group(1, 1), five = count_group(1, 5);
  CHECK(one >= 2 * five - 2 && one <= 2 * five + 2);
}

static void brake_is_read_every_round_for_launch(void)
{
  reset(BIT(F_BRAKE), false);
  run(5000);
  CHECK(count_group(1, 66) >= count_group(1, 5) - 1);
  reset(0, true);
  run(5000);
  CHECK(count_group(1, 66) > 0 && count_group(1, 66) < count_group(1, 5) / 3);
}

static void the_gear_stays_quick_next_to_the_temperature(void)
{
  reset(BIT(F_LEVER) | BIT(F_GEAR) | BIT(F_DSG), false);
  run(5000);
  const int a = count_group(2, 20), b = count_group(2, 2), t = count_group(2, 19);
  CHECK(a >= 2 * t - 2 && b >= 2 * t - 2 && t > 5);
}

static void the_requested_gear_comes_before_the_engaged_one(void)
{
  reset(BIT(F_GEAR) | BIT(F_GEAR_REQ), false);
  s_kmh = 20;
  run(3000);
  const float engaged = s_val[F_GEAR].v;
  CHECK(val(F_GEAR_REQ, 3) && s_val[F_GEAR].n > 0);
  s_target = '6';
  run(1000);
  CHECK(val(F_GEAR_REQ, 6) && val(F_GEAR, engaged));
  s_target = 'R';
  run(1000);
  CHECK(val(F_GEAR_REQ, -1));
  const int n = s_val[F_GEAR_REQ].n;
  s_target = '?';  // nieznany znak nie jest biegiem
  run(1000);
  CHECK(s_val[F_GEAR_REQ].n <= n + 1);
  reset(BIT(F_GEAR_REQ), false);
  run(2000);
  CHECK(val(F_GEAR_REQ, 3));  // także gdy tylko on jest na ekranie
}

// Zapłon bez silnika: zegary podają -60 °C, zanim czujnik oleju zacznie mierzyć (w aucie 2026-12-28).
static void a_temperature_below_the_sensor_range_is_no_data(void)
{
  reset(BIT(F_OIL) | BIT(F_OUTSIDE), false);
  s_oil = 70;
  run(3000);
  CHECK(s_val[F_OIL].n == 0 && s_val[F_OUTSIDE].n > 0 && r32_up(&s_r, R32_CLUSTER));
  s_oil = 85;
  run(1500);
  CHECK(val(F_OIL, -30));  // mróz to nadal pomiar
}

// W P i N skrzynia zgłasza wsteczny jako zadany, choć nic nie jest załączone (w aucie 2026-12-28).
static void neutral_and_park_have_no_gear(void)
{
  static const char L[] = "NP";
  for (int i = 0; i < 2; i++)
  {
    reset(BIT(F_GEAR) | BIT(F_GEAR_REQ), false);
    s_kmh = 0;
    s_target = 'R'; s_fis = s_lever[1] = L[i];
    run(3000);
    CHECK(val(F_GEAR, 0) && val(F_GEAR_REQ, 0));
    s_fis = s_lever[1] = 'R';
    run(500);
    CHECK(val(F_GEAR, -1) && val(F_GEAR_REQ, -1));
  }
}

static void slip_uses_the_shaft_of_the_engaged_gear(void)
{
  reset(BIT(F_SLIP) | BIT(F_GEAR), false);
  s_kmh = 0;
  s_target = '1';
  s_shaft[0] = 50; s_shaft[1] = 20; s_shaft[2] = 5;  // rusza: sprzęgło jeszcze ślizga
  run(3000);
  CHECK(val(F_SLIP, 960));
  s_target = '2';
  run(1500);
  CHECK(val(F_SLIP, 1440));
  s_target = s_fis = s_lever[1] = 'R';
  run(1500);
  CHECK(val(F_SLIP, 960));  // wsteczny jest na wałku 1
  s_lever[1] = s_fis = 'N';
  run(500);
  const int n = s_val[F_SLIP].n;
  run(2000);
  CHECK(s_val[F_SLIP].n == n);  // na luzie nic nie jest załączone
  reset(BIT(F_SLIP) | BIT(F_GEAR), false);
  memcpy(s_lever, "TT", 2);
  s_fis = '3'; s_target = '4';
  run(3000);
  CHECK(val(F_GEAR, 3) && s_val[F_SLIP].n == 0);  // w trakcie zmiany biegu nie wiadomo, które sprzęgło pracuje
  s_fis = '4';
  run(1500);
  CHECK(val(F_SLIP, 64));
}

static void lever_tt_is_m(void)
{
  reset(BIT(F_LEVER) | BIT(F_GEAR), false);
  memcpy(s_lever, "TT", 2);
  s_fis = '3';
  run(2000);
  CHECK(val(F_LEVER, LEVER_M) && val(F_GEAR, 3));
  memcpy(s_lever0, "PL", 2);  // stuknięcie +: tylko pole [0]
  run(500);
  CHECK(val(F_LEVER, LEVER_M));
  static const struct { char c; int v; } L[] = {{'P', LEVER_P}, {'R', LEVER_R}, {'N', LEVER_N}, {'D', LEVER_D}, {'S', LEVER_S}};
  for (int i = 0; i < 5; i++)
  {
    s_lever[0] = ' '; s_lever[1] = L[i].c;
    run(500);
    CHECK(val(F_LEVER, L[i].v));
  }
}

static void refused_channel_is_retried(void)
{
  reset(BIT(F_RPM), false);
  sim(0x01)->refuse = true;
  run(5000);
  CHECK(s_val[F_RPM].n == 0 && !r32_up(&s_r, R32_ENGINE));
  uint32_t t[9];
  const int n = setups(0x01, t, 9);
  CHECK(n >= 2 && n <= 4);
  for (int i = 1; i < n; i++) CHECK(t[i] - t[i - 1] >= 2000);
  sim(0x01)->refuse = false;
  run(2500);
  CHECK(s_val[F_RPM].n > 0 && r32_up(&s_r, R32_ENGINE));
}

static void a_silent_cluster_does_not_stop_the_engine(void)
{
  reset(ALL, false);
  sim(0x07)->silent = true;
  run(10000);
  CHECK(s_val[F_RPM].n > 100 && s_val[F_OIL].n == 0 && s_val[F_DSG].n > 0);
  CHECK(!r32_up(&s_r, R32_CLUSTER) && r32_up(&s_r, R32_DSG));
}

static void speed_has_an_age(void)
{
  reset(0, false);
  float v = -1;
  CHECK(!r32_speed(&s_r, s_now, 500, &v));
  run(2000);
  CHECK(r32_speed(&s_r, s_now, 500, &v) && v == 50);
  sim(0x01)->silent = true;
  run(600);
  CHECK(!r32_speed(&s_r, s_now, 500, &v));
}

static void a_busy_or_missing_group_keeps_the_channel(void)
{
  reset(ALL, false);
  sim(0x01)->busy_group = 1; sim(0x01)->busy_left = 2; sim(0x01)->reject_group = 4;
  run(5000);
  uint32_t t[9];
  uint8_t g[9];
  requests(0x01, g, t, 9);
  CHECK(g[0] == 1 && g[1] == 1 && g[2] == 1 && t[1] - t[0] >= 300 && t[2] - t[1] >= 300);
  CHECK(setups(0x01, NULL, 9) == 1 && val(F_LOAD, 42) && s_val[F_VOLT].n == 0);
}

static void engine_ask_does_not_stop_polling(void)
{
  reset(BIT(F_RPM), false);
  run(1000);
  const uint8_t q[] = {0x18, 0x02, 0xFF, 0x00};
  const uint8_t *resp; int len; bool failed;
  CHECK(!r32_engine_answer(&s_r, &resp, &len, &failed));
  CHECK(r32_engine_ask(&s_r, q, 4) && !r32_engine_ask(&s_r, q, 4));
  run(300);
  CHECK(r32_engine_answer(&s_r, &resp, &len, &failed) && !failed && len == 3 && resp[0] == 0x7F && resp[2] == 0x12);
  CHECK(!r32_engine_answer(&s_r, &resp, &len, &failed));
  const int n = s_val[F_RPM].n;
  run(500);
  CHECK(s_val[F_RPM].n > n && setups(0x01, NULL, 9) == 1);
}

static void engine_ask_fails_when_the_engine_is_gone(void)
{
  reset(0, false);
  sim(0x01)->silent = true;
  const uint8_t q[] = {0x18, 0x02, 0xFF, 0x00};
  const uint8_t *resp; int len; bool failed = false;
  CHECK(r32_engine_ask(&s_r, q, 4));
  run(4000);
  CHECK(r32_engine_answer(&s_r, &resp, &len, &failed) && failed);
}

static void paused_aux_channels_close_and_come_back(void)
{
  reset(ALL, false);
  run(1500);
  r32_pause_aux(&s_r, true);
  run(100);
  CHECK(r32_aux_closed(&s_r) && !sim(0x02)->open && !sim(0x07)->open);
  const int oil = s_val[F_OIL].n, rpm = s_val[F_RPM].n;
  run(3000);
  CHECK(s_val[F_OIL].n == oil && s_val[F_RPM].n > rpm);
  r32_pause_aux(&s_r, false);
  run(1500);
  CHECK(s_val[F_OIL].n > oil);
}

static void the_gear_is_the_one_engaged(void)
{
  int hold = 0;
  CHECK(r32_gear(" 3", " 4", 3000, 70, &hold) == 3);   // M: jak na FIS
  CHECK(r32_gear(" D", " 4", 3010, 70, &hold) == 4);   // D: 3010/70 = 43
  CHECK(r32_gear(" D", " 5", 3300, 70, &hold) == 4);   // zmiana biegu: ostatni pewny
  CHECK(r32_gear(" D", " 2", 0, 0, &hold) == 2);       // postój: bieg zadany
  CHECK(r32_gear(" R", " R", 0, 0, &hold) == -1);
  CHECK(r32_gear(" P", " N", 0, 0, &hold) == 0);
  CHECK(r32_gear(" N", " R", 0, 0, &hold) == 0 && r32_gear(" P", " R", 0, 0, &hold) == 0);  // R tylko przygotowany
  CHECK(r32_gear(" N", " 4", 3010, 70, &hold) == 0);  // toczy się na luzie
  CHECK(isnan(r32_gear("", "", 0, 0, &hold)));
}

static void an_old_speed_gives_no_gear(void)
{
  reset(ALL, false);
  s_kmh = 20;
  run(3000);
  CHECK(s_val[F_GEAR].n > 0);
  sim(0x01)->silent = true;
  run(1500);
  s_target = '6';
  const int n = s_val[F_GEAR].n;
  run(5000);
  CHECK(s_val[F_GEAR].n == n && val(F_LEVER, LEVER_D));  // D bez numeru, dźwignia dalej świeża
  s_fis = '4';
  run(1000);
  CHECK(s_val[F_GEAR].n > n && val(F_GEAR, 4));  // M: numer podaje sama skrzynia
}

static void a_dead_link_starts_every_channel_again(void)
{
  reset(ALL, false);
  run(1500);
  s_log_n = 0;
  r32_link_down(&s_r, s_now);
  CHECK(!r32_up(&s_r, R32_ENGINE) && r32_aux_closed(&s_r));
  for (int i = 0; i < SIMS; i++) s_sim[i].open = false;
  run(1900);
  CHECK(s_log_n == 0);  // żadnej starej ramki, nawet A8
  const int rpm = s_val[F_RPM].n;
  run(1500);
  CHECK(s_val[F_RPM].n > rpm && r32_up(&s_r, R32_DSG));
}

static void nothing_but_session_and_groups_is_sent(void)
{
  reset(ALL, true);
  run(8000);
  for (int i = 0; i < s_log_n; i++)
  {
    const tp20_frame_t *f = &s_log[i].f;
    if (f->id == 0x200) { CHECK(f->d[0] == 0x01 || f->d[0] == 0x02 || f->d[0] == 0x07); continue; }
    if ((f->d[0] & 0xF0) <= 0x30) CHECK(f->d[3] == 0x10 || f->d[3] == 0x21);
  }
}

int main(void)
{
  RUN(all_fields_arrive_when_logging);
  RUN(every_engine_group_comes_back_in_time_when_logging);
  RUN(unknown_groups_are_surveyed_for_the_raw_log);
  RUN(groups_only_for_the_log_are_not_read_without_it);
  RUN(unwanted_channels_are_closed);
  RUN(only_needed_groups_are_read);
  RUN(rpm_is_read_twice_as_often_as_speed);
  RUN(brake_is_read_every_round_for_launch);
  RUN(the_gear_stays_quick_next_to_the_temperature);
  RUN(the_requested_gear_comes_before_the_engaged_one);
  RUN(a_temperature_below_the_sensor_range_is_no_data);
  RUN(neutral_and_park_have_no_gear);
  RUN(slip_uses_the_shaft_of_the_engaged_gear);
  RUN(lever_tt_is_m);
  RUN(refused_channel_is_retried);
  RUN(a_silent_cluster_does_not_stop_the_engine);
  RUN(speed_has_an_age);
  RUN(a_busy_or_missing_group_keeps_the_channel);
  RUN(engine_ask_does_not_stop_polling);
  RUN(engine_ask_fails_when_the_engine_is_gone);
  RUN(paused_aux_channels_close_and_come_back);
  RUN(the_gear_is_the_one_engaged);
  RUN(an_old_speed_gives_no_gear);
  RUN(a_dead_link_starts_every_channel_again);
  RUN(nothing_but_session_and_groups_is_sent);
  printf("%d failed\n", s_failed);
  return s_failed != 0;
}
