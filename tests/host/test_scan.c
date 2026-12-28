#include "scan.h"
#include "sim_modules.h"

static r32_t s_r;
static scan_t s_s;

static void feed(uint32_t ms, bool until_idle)
{
  for (const uint32_t end = s_now + ms; s_now != end; s_now++)
  {
    tp20_frame_t f;
    while (arrived(s_now, &f)) { r32_rx(&s_r, &f, s_now); scan_rx(&s_s, &f, s_now); }
    while (r32_poll(&s_r, s_now, &f) || scan_poll(&s_s, s_now, &f)) sent(s_now, &f);
    if (until_idle && !scan_result(&s_s)->busy) return;
  }
}

static void reset(int kmh)
{
  sim_reset();
  s_kmh = kmh;
  r32_init(&s_r, on_value, NULL);
  r32_want(&s_r, (1u << F_COUNT) - 1, false);
  scan_init(&s_s, &s_r);
  feed(1500, false);
}

static const scan_module_t *result(uint8_t addr)
{
  for (int i = 0; i < SCAN_MODULES; i++) if (SCAN_ADDR[i] == addr) return &scan_result(&s_s)->m[i];
  return NULL;
}
static int index_of(uint8_t addr) { return (int)(result(addr) - scan_result(&s_s)->m); }
static void put(uint8_t addr, uint16_t code, uint8_t status)
{
  sim_t *s = sim(addr);
  s->dtc[s->dtc_n++] = (uint8_t)(code >> 8); s->dtc[s->dtc_n++] = (uint8_t)code; s->dtc[s->dtc_n++] = status;
}
static void scan_all(void) { CHECK(scan_start(&s_s)); feed(90000, true); CHECK(!scan_result(&s_s)->busy); }
static bool asked_service(uint8_t addr, uint8_t service)
{
  for (int i = 0; i < s_log_n; i++)
    if (s_log[i].f.id == 0x740u + addr && (s_log[i].f.d[0] & 0xF0) == 0x10 && s_log[i].f.d[3] == service) return true;
  return false;
}

static void every_module_is_read(void)
{
  reset(0);
  put(0x07, 1314, 0x23); put(0x03, 2214, 0x62);
  scan_all();
  for (int i = 0; i < SCAN_MODULES; i++) CHECK(scan_result(&s_s)->m[i].state == SCAN_OK);
  CHECK(result(0x07)->n == 1 && result(0x07)->code[0].code == 1314 && !result(0x07)->code[0].sae);
  CHECK(result(0x03)->n == 1 && result(0x2C)->n == 0);
  CHECK(s_now < 30000);
  for (int i = 0; i < SIMS; i++) CHECK(s_sim[i].module == 1 || s_sim[i].module == 2 || s_sim[i].module == 7 || !s_sim[i].open);
}

static void engine_falls_back_to_sae(void)
{
  reset(0);
  put(0x01, 0x0491, 0x62);
  scan_all();
  CHECK(result(0x01)->n == 1 && result(0x01)->code[0].sae && result(0x01)->code[0].code == 0x0491);
  CHECK(setups(0x01, NULL, 99) == 1);  // ten sam kanał co odczyt wartości
}

static void bordnetz_answer_in_parts_is_joined(void)
{
  reset(0);
  put(0x20, 1495, 0x62); put(0x20, 1499, 0x62); put(0x20, 1598, 0x23);
  sim(0x20)->parts = 3;
  scan_all();
  CHECK(result(0x20)->n == 3 && result(0x20)->code[2].code == 1598 && result(0x20)->code[2].status == 0x23);
}

static void a_busy_module_is_asked_again(void)
{
  reset(0);
  put(0x03, 2214, 0x62);
  sim(0x03)->busy_dtc = 3;
  scan_all();
  CHECK(result(0x03)->state == SCAN_OK && result(0x03)->n == 1);
}

static void abs_is_skipped_when_moving(void)
{
  reset(30);
  scan_all();
  CHECK(result(0x03)->state == SCAN_SKIPPED && setups(0x03, NULL, 9) == 0);
  CHECK(result(0x06)->state == SCAN_OK);
}

static void abs_is_skipped_without_speed(void)
{
  reset(0);
  sim(0x01)->silent = true;
  scan_all();
  CHECK(result(0x01)->state == SCAN_SILENT);
  CHECK(result(0x03)->state == SCAN_SKIPPED && setups(0x03, NULL, 9) == 0);
}

static void abs_is_dropped_when_the_car_starts(void)
{
  reset(0);
  sim(0x03)->busy_dtc = 9;  // kanał ABS potrwa ok. 3 s
  CHECK(scan_start(&s_s));
  while (!sim(0x03)->open && s_now < 60000) feed(1, false);
  CHECK(sim(0x03)->open);
  feed(300, false);
  CHECK(sim(0x03)->open);
  s_kmh = 5;
  feed(600, false);
  CHECK(!sim(0x03)->open && result(0x03)->state == SCAN_SKIPPED);
  feed(60000, true);
  CHECK(result(0x14)->state == SCAN_OK && setups(0x03, NULL, 9) == 1);
}

static void abs_is_dropped_when_the_speed_is_lost(void)
{
  reset(0);
  sim(0x03)->busy_dtc = 9;
  CHECK(scan_start(&s_s));
  while (!sim(0x03)->open && s_now < 60000) feed(1, false);
  sim(0x01)->silent = true;
  feed(1100, false);
  CHECK(!sim(0x03)->open && result(0x03)->state == SCAN_SKIPPED);
}

static void abs_answering_after_the_car_starts_is_closed(void)
{
  reset(0);
  CHECK(scan_start(&s_s));
  while (setups(0x03, NULL, 9) == 0 && s_now < 60000) feed(1, false);
  s_kmh = 5;
  s_r.speed = 5;  // auto rusza między otwarciem a odpowiedzią ABS
  feed(20, false);
  CHECK(sim(0x03)->opened == 1 && !sim(0x03)->open && result(0x03)->state == SCAN_SKIPPED);
  feed(60000, true);
  CHECK(!asked_service(0x03, 0x10) && result(0x14)->state == SCAN_OK && setups(0x03, NULL, 9) == 1);
}

static void a_dead_link_never_reports_a_clear(void)
{
  reset(0);
  put(0x07, 1314, 0x23);
  scan_all();
  CHECK(scan_clear(&s_s, index_of(0x07)));
  while (s_s.phase != PH_TALK && s_now < 60000) feed(1, false);  // kanał skanu otwarty, sesja w drodze
  s_log_n = 0;
  scan_link_down(&s_s);
  r32_link_down(&s_r, s_now);
  feed(1, false);
  CHECK(!asked_service(0x07, 0x14));
  feed(5000, true);
  CHECK(!scan_result(&s_s)->busy && result(0x07)->clear_failed && result(0x07)->n == 1);
}

static void clearing_abs_has_the_same_guard(void)
{
  reset(30);
  put(0x03, 2214, 0x62);
  CHECK(scan_clear(&s_s, index_of(0x03)));
  feed(20000, true);
  CHECK(sim(0x03)->dtc_n == 3 && result(0x03)->clear_failed && setups(0x03, NULL, 9) == 0);
}

static void clear_reads_the_memory_again(void)
{
  reset(0);
  put(0x07, 1314, 0x23); put(0x20, 1598, 0x23); put(0x01, 0x0491, 0x62);
  scan_all();
  CHECK(scan_clear(&s_s, index_of(0x07)));
  CHECK(scan_result(&s_s)->busy && scan_result(&s_s)->clearing);
  feed(20000, true);
  CHECK(sim(0x07)->dtc_n == 0 && result(0x07)->n == 0 && result(0x07)->state == SCAN_OK && !result(0x07)->clear_failed);
  CHECK(sim(0x20)->dtc_n == 3 && result(0x20)->n == 1 && sim(0x01)->dtc_n == 3);  // inne moduły nietknięte
  CHECK(scan_clear(&s_s, index_of(0x01)));
  feed(20000, true);
  CHECK(sim(0x01)->dtc_n == 0 && result(0x01)->n == 0 && !result(0x01)->clear_failed);
}

static void refused_clear_is_reported(void)
{
  const uint8_t addr[] = {0x07, 0x01};
  for (int i = 0; i < 2; i++)
  {
    reset(0);
    put(addr[i], 1314, 0x23);
    sim(addr[i])->refuse_clear = true;
    scan_all();
    CHECK(scan_clear(&s_s, index_of(addr[i])));
    feed(20000, true);
    CHECK(result(addr[i])->clear_failed && result(addr[i])->n == 1);
    scan_all();
    CHECK(!result(addr[i])->clear_failed);  // nowy odczyt zaczyna od nowa
  }
}

static void unanswered_clear_keeps_the_codes_and_is_reported(void)
{
  reset(0);
  put(0x07, 1314, 0x23);
  scan_all();
  sim(0x07)->silent = true;
  CHECK(scan_clear(&s_s, index_of(0x07)));
  feed(20000, true);
  CHECK(result(0x07)->clear_failed && result(0x07)->n == 1);
}

static void a_silent_module_does_not_stop_the_scan(void)
{
  reset(0);
  sim(0x09)->silent = true;
  sim(0x21)->refuse = true;
  scan_all();
  CHECK(result(0x09)->state == SCAN_SILENT && result(0x0A)->state == SCAN_OK);
  CHECK(result(0x21)->state == SCAN_ERROR && setups(0x21, NULL, 9) == 2 && result(0x22)->state == SCAN_OK);
}

static void aux_channels_come_back(void)
{
  reset(0);
  scan_all();
  const int oil = s_val[F_OIL].n, dsg = s_val[F_DSG].n;
  feed(4000, false);
  CHECK(s_val[F_OIL].n > oil && s_val[F_DSG].n > dsg);
}

static void only_one_job_at_a_time(void)
{
  reset(0);
  CHECK(!scan_clear(&s_s, -1) && !scan_clear(&s_s, SCAN_MODULES));
  CHECK(scan_start(&s_s) && !scan_start(&s_s) && !scan_clear(&s_s, 0));
}

static void a_scan_never_clears(void)
{
  reset(0);
  put(0x07, 1314, 0x23);
  scan_all();
  for (int i = 0; i < SCAN_MODULES; i++) CHECK(!asked_service(SCAN_ADDR[i], 0x14));
}

static r32_raw_t s_raw[300];
static int s_raw_n;
static void on_raw(void *ctx, const r32_raw_t *r) { (void)ctx; if (r->ch == RAW_HALDEX && s_raw_n < 300) s_raw[s_raw_n++] = *r; }
static void data_all(int kmh) { reset(kmh); s_r.raw = on_raw; s_raw_n = 0; }

static void haldex_data_is_read_once_at_a_standstill(void)
{
  data_all(0);
  put(0x0A, 1000, 0x62);
  scan_all();
  s_log_n = 0;
  CHECK(scan_data(&s_s) && !scan_data(&s_s) && !scan_start(&s_s) && scan_result(&s_s)->reading);
  feed(60000, true);
  const scan_result_t *r = scan_result(&s_s);
  CHECK(!r->busy && !r->reading && r->data == SCAN_OK && r->groups == 3 && s_raw_n == 3);
  CHECK(s_raw[0].group == 1 && s_raw[0].len == 12 && s_raw[0].d[2] == 130 && s_raw[1].group == 125 && s_raw[2].group == 255);
  CHECK(count_group(0x0A, 1) == 1 && count_group(0x0A, 254) == 1 && count_group(0x0A, 0) == 0);
  CHECK(result(0x0A)->state == SCAN_OK && result(0x0A)->n == 1);  // wynik skanu błędów zostaje
  CHECK(!asked_service(0x0A, 0x14) && !asked_service(0x0A, 0x18) && !sim(0x0A)->open);
  for (int i = 0; i < SCAN_MODULES; i++) if (SCAN_ADDR[i] != 0x0A && SCAN_ADDR[i] != 1 && SCAN_ADDR[i] != 2 && SCAN_ADDR[i] != 7) CHECK(setups(SCAN_ADDR[i], NULL, 9) == 0);
}
static void haldex_data_is_not_read_when_moving(void)
{
  data_all(5);
  scan_data(&s_s);
  feed(20000, true);
  CHECK(scan_result(&s_s)->data == SCAN_SKIPPED && setups(0x0A, NULL, 9) == 0);
  data_all(0);
  sim(0x01)->silent = true;  // brak prędkości
  feed(1000, false);
  scan_data(&s_s);
  feed(20000, true);
  CHECK(scan_result(&s_s)->data == SCAN_SKIPPED && setups(0x0A, NULL, 9) == 0);
}
static void haldex_is_dropped_when_the_car_starts(void)
{
  data_all(0);
  scan_data(&s_s);
  feed(1500, true);
  CHECK(sim(0x0A)->open && scan_result(&s_s)->busy);
  s_kmh = 5;
  feed(1000, true);
  CHECK(!sim(0x0A)->open && !scan_result(&s_s)->busy && scan_result(&s_s)->data == SCAN_SKIPPED);
  CHECK(scan_result(&s_s)->group < 255 && count_group(0x0A, 255) == 0);  // przerwane w połowie
}
static void a_group_that_breaks_the_channel_is_passed_over(void)
{
  data_all(0);
  sim(0x0A)->mute_group = 40;
  scan_data(&s_s);
  feed(90000, true);
  CHECK(scan_result(&s_s)->data == SCAN_OK && s_raw_n == 3 && count_group(0x0A, 41) == 1 && setups(0x0A, NULL, 9) == 2);
}
static void haldex_data_survives_a_dead_link(void)
{
  data_all(0);
  scan_data(&s_s);
  feed(1500, true);
  scan_link_down(&s_s);
  feed(5000, true);
  CHECK(!scan_result(&s_s)->busy && scan_result(&s_s)->data == SCAN_ERROR && result(0x0A)->state == SCAN_NONE);
  CHECK(scan_start(&s_s));
}

int main(void)
{
  RUN(haldex_data_is_read_once_at_a_standstill);
  RUN(haldex_data_is_not_read_when_moving);
  RUN(haldex_is_dropped_when_the_car_starts);
  RUN(a_group_that_breaks_the_channel_is_passed_over);
  RUN(haldex_data_survives_a_dead_link);
  RUN(every_module_is_read);
  RUN(engine_falls_back_to_sae);
  RUN(bordnetz_answer_in_parts_is_joined);
  RUN(a_busy_module_is_asked_again);
  RUN(abs_is_skipped_when_moving);
  RUN(abs_is_skipped_without_speed);
  RUN(abs_is_dropped_when_the_car_starts);
  RUN(abs_is_dropped_when_the_speed_is_lost);
  RUN(abs_answering_after_the_car_starts_is_closed);
  RUN(a_dead_link_never_reports_a_clear);
  RUN(clearing_abs_has_the_same_guard);
  RUN(clear_reads_the_memory_again);
  RUN(refused_clear_is_reported);
  RUN(unanswered_clear_keeps_the_codes_and_is_reported);
  RUN(a_silent_module_does_not_stop_the_scan);
  RUN(aux_channels_come_back);
  RUN(only_one_job_at_a_time);
  RUN(a_scan_never_clears);
  printf("%d failed\n", s_failed);
  return s_failed != 0;
}
