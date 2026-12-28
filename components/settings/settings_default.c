#include "settings.h"
#include "car.h"

const settings_t SETTINGS_DEFAULT = {
    .big = {P_RPM, P_LEVER, P_SPEED, P_OIL, P_COOLANT, P_DSG, P_VOLT},
    .dial = {P_RPM, P_LEVER, P_OIL, P_DSG, P_COOLANT},
    .grid = {P_RPM, P_LEVER, P_SPEED, P_OIL, P_DSG, P_COOLANT},
    .chart = {P_OIL, P_DSG},
    .limit = {[0 ... PARAMS_MAX - 1] = {LIMIT_DEFAULT, LIMIT_DEFAULT, LIMIT_DEFAULT}},
    .page = 0,
    .bright = 100,
    .light = 0,
    .lang = LANG_PL,
};
