#include "dtc_text.h"

#include <stddef.h>
#include <string.h>

static const struct { const char *num; const char *text[LANG_COUNT]; } CODES[] = {
    {"16684", {"wypadanie zapłonów (losowe albo kilka cylindrów)", "random or multiple cylinder misfire"}},
    {"16875", {"powietrze wtórne, rząd 1: za mały przepływ (pompa, przekaźnik, wąż, zawór)",
               "secondary air, bank 1: insufficient flow (pump, relay, hose, valve)"}},
    {"16876", {"powietrze wtórne, rząd 2: za mały przepływ (pompa, przekaźnik, wąż, zawór)",
               "secondary air, bank 2: insufficient flow (pump, relay, hose, valve)"}},
    {"02214", {"ostrzeżenie o ciśnieniu w oponach: zresetować kontrolę ciśnienia",
               "tire pressure warning: reset the pressure monitor"}},
    {"01495", {"żarówka świateł drogowych lewa M30: przerwa albo zwarcie do plusa",
               "left high beam bulb M30: open circuit or short to plus"}},
    {"01499", {"żarówka świateł drogowych prawa M32: przerwa albo zwarcie do plusa",
               "right high beam bulb M32: open circuit or short to plus"}},
    {"01598", {"napięcie akumulatora za niskie (akumulator, przewody, masa)",
               "battery voltage too low (battery, wiring, ground)"}},
    {"01134", {"syrena alarmu H12: brak komunikacji (bezpiecznik, przewody, akumulator syreny)",
               "alarm horn H12: no communication (fuse, wiring, horn battery)"}},
    {"01135", {"czujniki ochrony wnętrza: przerwa w obwodzie (przewody, brak czujników)",
               "interior monitoring sensors: open circuit (wiring, sensors missing)"}},
    {"01274", {"silnik klapy nawiewu V71: przewody, zablokowana klapa albo silnik",
               "air flow flap motor V71: wiring, blocked flap or motor"}},
    {"00229", {"ciśnienie czynnika chłodniczego poza zakresem (ilość czynnika, czujnik)",
               "refrigerant pressure out of range (refrigerant level, sensor)"}},
};
#define N (int)(sizeof(CODES) / sizeof(CODES[0]))

const char *dtc_known(int i) { return i >= 0 && i < N ? CODES[i].num : NULL; }

const char *dtc_description(lang_t l, const char *num)
{
  for (int i = 0; i < N; i++)
  {
    if (strcmp(CODES[i].num, num) == 0)
    {
      return CODES[i].text[l];
    }
  }
  return NULL;
}

bool dtc_ignored(uint8_t addr, const char *num)
{
  return addr == 0x20 && (strcmp(num, "01495") == 0 || strcmp(num, "01499") == 0);
}
