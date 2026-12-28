#include "theme.h"

static bool s_light;
static int s_bright = 100;

void theme_set(bool light, int bright_pct)
{
  s_light = light;
  s_bright = LV_CLAMP(BRIGHT_MIN, bright_pct, 100);
}

lv_color_t theme(theme_id_t id)
{
  static const uint32_t C[TH_COUNT][2] = {
      [TH_BG] = {0x05070a, 0xe9edf2},        [TH_PANEL] = {0x0e141c, 0xffffff},   [TH_BORDER] = {0x1c2633, 0xcfd6df},
      [TH_TRACK] = {0x18202b, 0xd9dfe6},     [TH_SECONDARY] = {0x8a98aa, 0x5b6676}, [TH_LABEL] = {0xcfd8e3, 0x2a3340},
      [TH_TEXT] = {0xffffff, 0x0d1117},      [TH_ACCENT] = {0x35d0a5, 0x0e9f78},  [TH_SERIES2] = {0xb39dff, 0x6d4bd8}, [TH_COLD] = {0x4aa8ff, 0x1c6fd6},
      [TH_WARN] = {0xffb020, 0xd98300},      [TH_CRIT] = {0xff3b30, 0xd92d20},    [TH_OK_BG] = {0x06301f, 0xd8f5ea},
      [TH_WARN_BG] = {0x3a2a05, 0xfff1d6},   [TH_CRIT_BG] = {0x3d0f0c, 0xfde0dd},
  };
  const uint32_t c = C[id][s_light];
#define DIM(shift) (uint8_t)(((c >> (shift)) & 0xFF) * (unsigned)s_bright / 100)
  return lv_color_make(DIM(16), DIM(8), DIM(0));
}

lv_color_t theme_zone(zone_t z, theme_id_t normal)
{
  static const uint8_t T[] = {[Z_OK] = TH_ACCENT, [Z_COLD] = TH_COLD, [Z_WARN] = TH_WARN, [Z_CRIT] = TH_CRIT};
  return theme(z == Z_NONE ? normal : T[z]);
}
