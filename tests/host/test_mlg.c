#include "check.h"
#include "log_logic.h"
#include "mlg.h"
#include <string.h>

static uint32_t be(const uint8_t *p, int n) { uint32_t v = 0; while (n--) v = v << 8 | *p++; return v; }

static void mlg_file_has_36_fields(void)
{
  uint8_t h[4096];
  const size_t n = mlg_build_header(h, sizeof(h), LOG_FIELDS, LOG_N, "R32 0.1.0", 0);
  CHECK(LOG_N == 36 && n == 22 + 36 * 55 + 10 && n == mlg_header_size(LOG_N, "R32 0.1.0"));
  CHECK(memcmp(h, "MLVLG\0\0\1", 8) == 0 && be(h + 14, 4) == n && be(h + 18, 2) == 144 && be(h + 20, 2) == 36);
  CHECK(h[22] == 7 && strcmp((char *)h + 23, "RPM") == 0 && strcmp((char *)h + 22 + 35, "rpm") == 0);
  for (int i = 0; i < LOG_N; i++)
  {
    CHECK(strlen(LOG_FIELDS[i].name) > 0);
    for (const char *c = LOG_FIELDS[i].name; *c; c++) CHECK(*c >= 0x20 && *c < 0x7F);
    for (const char *c = LOG_FIELDS[i].units; *c; c++) CHECK(*c >= 0x20 && *c < 0x7F);
  }
  CHECK(mlg_build_header(h, n - 1, LOG_FIELDS, LOG_N, "R32 0.1.0", 0) == 0);
}

static void a_record_is_149_bytes_with_a_sum(void)
{
  float v[LOG_N] = {3250, 87, -10};
  uint8_t r[160];
  CHECK(mlg_record_size(LOG_N) == 149 && mlg_build_record(r, sizeof(r), 7, 50000, v, LOG_N) == 149);
  CHECK(r[0] == 0 && r[1] == 7 && be(r + 2, 2) == 5000 && be(r + 4, 4) == 0x454B2000u);
  uint8_t sum = 0;
  for (int i = 4; i < 148; i++) sum = (uint8_t)(sum + r[i]);
  CHECK(sum == r[148]);
  CHECK(mlg_build_record(r, 148, 0, 0, v, LOG_N) == 0);
}

int main(void)
{
  RUN(mlg_file_has_36_fields);
  RUN(a_record_is_149_bytes_with_a_sum);
  printf("%d failed\n", s_failed);
  return s_failed != 0;
}
