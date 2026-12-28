#include "check.h"
#include "log_logic.h"
#include <math.h>
#include <string.h>

#define MUCH 1000000
static log_logic_t l;
static void clear(void) { memset(&l, 0, sizeof(l)); }

static void card_starts_the_log(void)
{
  clear();
  CHECK(log_step(&l, false, true, 0) == LOG_KEEP && l.state == LOG_NO_CARD);
  CHECK(log_step(&l, true, true, MUCH) == LOG_START && l.state == LOG_REC);
  CHECK(log_step(&l, true, true, MUCH) == LOG_KEEP && l.state == LOG_REC);
}
static void removed_card_stops_it(void)
{
  clear();
  log_step(&l, true, true, MUCH);
  CHECK(log_step(&l, false, false, 0) == LOG_STOP && l.state == LOG_NO_CARD);
  CHECK(log_step(&l, false, true, 0) == LOG_KEEP);
}
static void card_put_back_starts_a_new_file(void)
{
  clear();
  log_step(&l, true, true, MUCH);
  log_step(&l, false, true, 0);
  CHECK(log_step(&l, true, true, MUCH) == LOG_START);
}
static void write_error_stops_until_the_next_card(void)
{
  clear();
  log_step(&l, true, true, MUCH);
  CHECK(log_step(&l, true, false, MUCH) == LOG_STOP && l.state == LOG_FAILED);
  CHECK(log_step(&l, true, true, MUCH) == LOG_KEEP && l.state == LOG_FAILED);
  log_step(&l, false, true, 0);
  CHECK(log_step(&l, true, true, MUCH) == LOG_START);
}
static void full_card_stops_and_is_reported(void)
{
  clear();
  CHECK(log_step(&l, true, true, 4096) == LOG_START);
  CHECK(log_step(&l, true, true, 4095) == LOG_STOP && l.state == LOG_FULL);
  CHECK(log_step(&l, true, true, MUCH) == LOG_KEEP && l.state == LOG_FULL);
  clear();
  CHECK(log_step(&l, true, true, 100) == LOG_KEEP && l.state == LOG_FULL);
}
static int next(const char *const *names, int n) { int k = 1; while (n--) k = log_next_number(k, *names++); return k; }
static void next_number_ignores_other_files(void)
{
  CHECK(next((const char *[]){"r32_0007.mlg", "R32_0002.MLG", "foto.jpg"}, 3) == 8);
  CHECK(next(NULL, 0) == 1);
  CHECK(next((const char *[]){"r32_9999.mlg", "r32_0001.mlg"}, 2) == -1);
  CHECK(next((const char *[]){"r32_00x7.mlg", "r32_12345.mlg", "r32_0007.txt", "r32_.mlg", ""}, 5) == 1);
  CHECK(next((const char *[]){"r32_0007.mlg", "R32_0008.CSV"}, 2) == 9);  // surowy log też ma swój numer
}
static void missing_value_is_zero_and_link_is_zero(void)
{
  car_t c;
  float v[LOG_N];
  memset(&c, 0, sizeof(c));
  car_set(&c, F_RPM, 3250, 1000);
  car_set(&c, F_OIL, 103, 1000);
  car_set(&c, F_GEAR, 4, 1000);
  car_set(&c, F_LEVER, LEVER_D, 1000);
  log_row(&c, (bool[3]){true, false, true}, 1000, v);
  CHECK(v[0] == 3250 && v[1] == 0 && v[3] == 103 && v[9] == 4 && v[10] == LEVER_D && v[12] == 0);
  CHECK(v[13] == 1 && v[14] == 0 && v[15] == 1);
  log_row(&c, (bool[3]){false, false, false}, 7000, v);
  for (int i = 0; i < LOG_N; i++) CHECK(v[i] == 0);
}
static float logged(const char *name, const float *v)
{
  for (int i = 0; i < LOG_N; i++) if (strcmp(LOG_FIELDS[i].name, name) == 0) return v[i];
  printf("     brak pola %s\n", name);
  return -999;
}
static void every_known_value_is_logged(void)
{
  car_t c;
  float v[LOG_N];
  memset(&c, 0, sizeof(c));
  for (int f = 0; f < F_COUNT; f++) car_set(&c, f, (float)(100 + f), 0);
  c.sprint.result = 6.5f;
  log_row(&c, (bool[3]){true, true, true}, 0, v);
  for (int f = 0; f < F_COUNT; f++)
  {
    int n = 0;
    for (int i = 0; i < LOG_N; i++) n += v[i] == (float)(100 + f);
    CHECK(n == 1);
  }
  for (int i = 0; i < LOG_N; i++)
  {
    CHECK(LOG_FIELDS[i].name[0] != 0);
    for (int k = 0; k < i; k++) CHECK(strcmp(LOG_FIELDS[i].name, LOG_FIELDS[k].name) != 0);
  }
  CHECK(logged("Gear requested", v) == 100 + F_GEAR_REQ && logged("Air flow", v) == 100 + F_MAF && logged("Ignition", v) == 100 + F_IGN);
  CHECK(logged("Clutch slip", v) == 100 + F_SLIP && logged("0-100", v) == 6.5f && fabsf(logged("Fuel rate", v) - 0.3287f * (100 + F_MAF)) < 0.1f && logged("Fuel per 100 km", v) > 0);
  CHECK(mlg_header_size(LOG_N, "R32 0123456789012345678901234567") <= 4096);  // bufor w log_task.c
}
static void raw_lines_look_like_the_picans(void)
{
  char t[RAW_LINE_MAX];
  const r32_raw_t a = {.t = 13345, .ch = R32_ENGINE, .group = 20, .len = 6, .d = {0x22, 75, 128, 0x1A, 0, 67}};
  int n = log_raw_line(t, &a, 1000);
  CHECK(strcmp(t, "12.345,silnik,20,22/75/128;1A/0/67\n") == 0 && n == (int)strlen(t));
  r32_raw_t b = {.t = 5, .ch = R32_CLUSTER, .group = 113, .len = RAW_BYTES};
  memset(b.d, 255, RAW_BYTES);
  b.t = 4000000000u;
  n = log_raw_line(t, &b, 0);  // najdłuższy możliwy mieści się cały
  const r32_raw_t h = {.ch = RAW_HALDEX, .group = 2, .len = 3, .d = {5, 10, 130}};
  char u[RAW_LINE_MAX];
  log_raw_line(u, &h, 0);
  CHECK(strcmp(u, "0.000,Haldex,2,05/10/130\n") == 0);
  CHECK(n == (int)strlen(t) && t[n - 1] == '\n' && strstr(t, ",zegary,113,FF/255/255;") != NULL);
}
static void launch_is_logged(void)
{
  car_t c;
  float v[LOG_N];
  memset(&c, 0, sizeof(c));
  static const float V[F_COUNT] = {[F_COOLANT] = 90, [F_OIL] = 90, [F_DSG] = 90, [F_BRAKE] = 3, [F_LEVER] = LEVER_S};
  for (int f = 0; f < F_COUNT; f++) car_set(&c, f, V[f], 0);
  log_row(&c, (bool[3]){true, true, true}, 0, v);
  CHECK(v[12] == 1 && v[11] == 3);
}

int main(void)
{
  RUN(card_starts_the_log);
  RUN(removed_card_stops_it);
  RUN(card_put_back_starts_a_new_file);
  RUN(write_error_stops_until_the_next_card);
  RUN(full_card_stops_and_is_reported);
  RUN(next_number_ignores_other_files);
  RUN(missing_value_is_zero_and_link_is_zero);
  RUN(every_known_value_is_logged);
  RUN(raw_lines_look_like_the_picans);
  RUN(launch_is_logged);
  printf("%d failed\n", s_failed);
  return s_failed != 0;
}
