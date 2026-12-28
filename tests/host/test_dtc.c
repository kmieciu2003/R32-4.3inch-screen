#include "check.h"
#include "dtc.h"
#include <string.h>

static bool text_is(uint16_t code, bool sae, const char *num, const char *pcode)
{
  char a[8], b[8];
  dtc_text(&(dtc_t){.code = code, .sae = sae}, a, b);
  return strcmp(a, num) == 0 && strcmp(b, pcode) == 0;
}

static void sae_codes_become_vag_numbers(void)
{
  CHECK(text_is(0x0491, true, "16875", "P0491"));
  CHECK(text_is(0x1114, true, "17522", "P1114"));
  CHECK(text_is(0xC100, true, "U0100", ""));
  CHECK(text_is(0x2181, true, "P2181", ""));
  CHECK(text_is(0x04AB, true, "P04AB", ""));  // cyfry hex: brak numeru VAG
}

static void vag_numbers_get_their_p_code(void)
{
  CHECK(text_is(1314, false, "01314", ""));
  CHECK(text_is(16875, false, "16875", "P0491"));
  CHECK(text_is(17522, false, "17522", "P1114"));
  CHECK(text_is(65535, false, "65535", ""));
}

static void active_is_both_bits(void)
{
  CHECK(dtc_active(&(dtc_t){.status = 0x62}) && dtc_active(&(dtc_t){.status = 0xE8}));
  CHECK(!dtc_active(&(dtc_t){.status = 0x23}) && !dtc_active(&(dtc_t){.status = 0x40}));
}

static void answers_are_parsed(void)
{
  dtc_t d[3];
  const uint8_t two[] = {0x58, 0x03, 0x05, 0x22, 0x23, 0x05, 0xD7, 0x62, 0x05};  // ostatni ucięty
  CHECK(dtc_parse(two, sizeof(two), false, d, 3) == 2 && d[0].code == 1314 && d[0].status == 0x23 && d[1].code == 1495);
  const uint8_t none[] = {0x58, 0x00};
  CHECK(dtc_parse(none, 2, false, d, 3) == 0);
  const uint8_t no[] = {0x7F, 0x18, 0x12};
  CHECK(dtc_parse(no, 3, false, d, 3) < 0 && dtc_parse(no, 0, false, d, 3) < 0);
  uint8_t many[2 + 30] = {0x58, 10};
  CHECK(dtc_parse(many, sizeof(many), true, d, 3) == 3 && d[0].sae);
}

int main(void)
{
  RUN(sae_codes_become_vag_numbers);
  RUN(vag_numbers_get_their_p_code);
  RUN(active_is_both_bits);
  RUN(answers_are_parsed);
  printf("%d failed\n", s_failed);
  return s_failed != 0;
}
