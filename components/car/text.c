#include "text.h"

const char *tr(lang_t l, text_id_t id)
{
  static const char *const TEXT[T_COUNT][LANG_COUNT] = {
#define X(id, pl, en) [T_##id] = {pl, en},
      TEXTS(X)
#undef X
  };
  return TEXT[id][l];
}

const char *module_name(lang_t l, int module)
{
  static const char *const MODULES[18][LANG_COUNT] = {
      {"silnik", "engine"},     {"DSG", "DSG"},         {"ABS", "ABS"},         {"doświetl.", "bend light"},
      {"zegary", "cluster"},    {"wspomag.", "steering"}, {"Haldex", "Haldex"}, {"gateway", "gateway"},
      {"Bordnetz", "Bordnetz"}, {"KSG", "KSG"},         {"drzwi 1", "door 1"},  {"drzwi 2", "door 2"},
      {"drzwi 3", "door 3"},    {"drzwi 4", "door 4"},  {"J0527", "J0527"},     {"Climatr.", "Climatr."},
      {"0x05 ?", "0x05 ?"},     {"0x14 ?", "0x14 ?"},
  };
  return MODULES[module][l];
}
