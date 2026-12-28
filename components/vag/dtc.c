#include "dtc.h"

#include <stdio.h>

// Numery VAG: P0nnn = 16384 + n, P1nnn = 17408 + n (n - trzy cyfry dziesiętne).
#define VAG_P0 16384
#define VAG_P1 17408

int dtc_parse(const uint8_t *resp, int len, bool sae, dtc_t *out, int max)
{
  if (len < 2 || resp[0] != 0x58)
  {
    return -1;
  }
  int n = 0;
  for (int i = 2; i + 2 < len && n < max; i += 3)
  {
    out[n++] = (dtc_t){.code = (uint16_t)(resp[i] << 8 | resp[i + 1]), .status = resp[i + 2], .sae = sae};
  }
  return n;
}

void dtc_text(const dtc_t *d, char num[8], char pcode[8])
{
  pcode[0] = '\0';
  if (!d->sae)
  {
    snprintf(num, 8, "%05u", d->code);
    if (d->code >= VAG_P0 && d->code < VAG_P0 + 1000)
    {
      snprintf(pcode, 8, "P0%03u", d->code - VAG_P0);
    }
    else if (d->code >= VAG_P1 && d->code < VAG_P1 + 1000)
    {
      snprintf(pcode, 8, "P1%03u", d->code - VAG_P1);
    }
    return;
  }
  char sae[8];
  const unsigned digit = (d->code >> 12) & 3, h = (d->code >> 8) & 15, t = (d->code >> 4) & 15, u = d->code & 15;
  snprintf(sae, sizeof(sae), "%c%u%03X", "PCBU"[d->code >> 14], digit, d->code & 0xFFFu);
  if (d->code >> 14 == 0 && digit <= 1 && h <= 9 && t <= 9 && u <= 9)
  {
    snprintf(num, 8, "%05u", (digit ? VAG_P1 : VAG_P0) + h * 100 + t * 10 + u);
    snprintf(pcode, 8, "%s", sae);
    return;
  }
  snprintf(num, 8, "%s", sae);
}

bool dtc_active(const dtc_t *d) { return (d->status & 0x60) == 0x60; }
