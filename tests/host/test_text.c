#include "car.h"
#include "check.h"
#include "dtc_text.h"
#include "scan.h"
#include <string.h>

static void every_text_has_both_languages(void)
{
  for (int l = 0; l < LANG_COUNT; l++)
  {
    for (int i = 0; i < T_COUNT; i++) CHECK(tr(l, i) != NULL && (tr(l, i)[0] != '\0' || i == T_EMPTY));
    for (int i = 0; i < SCAN_MODULES; i++) CHECK(module_name(l, i) && module_name(l, i)[0]);
    for (int p = 0; p < P_COUNT; p++) CHECK(tr(l, PARAMS[p].label)[0]);
  }
  CHECK(strcmp(tr(LANG_PL, T_SETTINGS), "USTAWIENIA") == 0 && strcmp(tr(LANG_EN, T_SETTINGS), "SETTINGS") == 0);
}

static void every_described_code_has_both_languages(void)
{
  int n = 0;
  for (const char *num; (num = dtc_known(n)) != NULL; n++)
    for (int l = 0; l < LANG_COUNT; l++) CHECK(dtc_description(l, num) && dtc_description(l, num)[0]);
  CHECK(n == 11);
  CHECK(strstr(dtc_description(LANG_PL, "16875"), "powietrze wtórne") != NULL);
  CHECK(strstr(dtc_description(LANG_EN, "16875"), "secondary air") != NULL);
  CHECK(dtc_description(LANG_PL, "12345") == NULL);
}

static void only_the_led_high_beams_are_ignored(void)
{
  CHECK(dtc_ignored(0x20, "01495") && dtc_ignored(0x20, "01499"));
  CHECK(!dtc_ignored(0x20, "01598") && !dtc_ignored(0x01, "01495"));
}

static void modules_are_named_in_the_order_of_the_scan(void)
{
  CHECK(SCAN_ADDR[0] == 0x01 && strcmp(module_name(LANG_PL, 0), "silnik") == 0);
  CHECK(SCAN_ADDR[2] == 0x03 && strcmp(module_name(LANG_PL, 2), "ABS") == 0);
  CHECK(SCAN_ADDR[8] == 0x20 && strcmp(module_name(LANG_PL, 8), "Bordnetz") == 0);
  CHECK(SCAN_ADDR[15] == 0x2C && strcmp(module_name(LANG_EN, 15), "Climatr.") == 0);
}

int main(void)
{
  RUN(every_text_has_both_languages);
  RUN(every_described_code_has_both_languages);
  RUN(only_the_led_high_beams_are_ignored);
  RUN(modules_are_named_in_the_order_of_the_scan);
  printf("%d failed\n", s_failed);
  return s_failed != 0;
}
