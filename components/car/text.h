#pragma once

// Wszystkie teksty ekranu, po jednej kolumnie na język. Nowy język: wartość w lang_t, kolumna w TEXTS
// i MODULES (text.c) oraz w tabeli opisów (dtc_text.c).
typedef enum { LANG_PL, LANG_EN, LANG_COUNT } lang_t;

#define TEXTS(X) \
  X(EMPTY, "", "") \
  /* wartości */ \
  X(RPM, "OBROTY", "RPM") X(SPEED, "PRĘDKOŚĆ", "SPEED") X(LEVER, "BIEG", "GEAR") X(OIL, "OLEJ", "OIL") \
  X(DSG, "DSG", "DSG") X(COOLANT, "PŁYN", "COOLANT") X(VOLT, "NAPIĘCIE", "VOLTAGE") X(INTAKE, "DOLOT", "INTAKE") \
  X(LOAD, "OBCIĄŻENIE", "LOAD") X(OUTSIDE, "ZEWN.", "OUTSIDE") X(LAUNCH, "LAUNCH", "LAUNCH") \
  X(GEAR, "BIEG AKT.", "GEAR NOW") X(GEAR_REQ, "BIEG ZAD.", "GEAR REQ.") \
  X(FUEL_H, "SPAL. / H", "FUEL / H") X(FUEL_100, "SPAL. / 100", "FUEL / 100") X(MAF, "POWIETRZE", "AIR FLOW") \
  X(TRIM1, "KOREKTA 1", "TRIM 1") X(TRIM2, "KOREKTA 2", "TRIM 2") X(SPRINT, "0-100 km/h", "0-100 km/h") X(SLIP, "POŚLIZG", "CLUTCH SLIP") \
  X(U_LH, "l/h", "l/h") X(U_L100, "l/100", "l/100") X(U_GS, "g/s", "g/s") X(U_S, "s", "s") \
  X(U_RPM, "obr/min", "rpm") X(U_KMH, "km/h", "km/h") X(U_C, "°C", "°C") X(U_V, "V", "V") X(U_PCT, "%", "%") \
  /* LAUNCH */ \
  X(L_READY, "GOTOWY", "READY") X(L_LEVER, "DŹWIGNIA", "LEVER") X(L_SM, "S / M", "S / M") \
  X(L_MOVING, "JEDZIE", "MOVING") X(L_BRAKE, "HAMULEC", "BRAKE") \
  /* wybór parametru i panel */ \
  X(PICK, "WYBIERZ PARAMETR", "CHOOSE A VALUE") X(SETTINGS, "USTAWIENIA", "SETTINGS") X(CLOSE, "ZAMKNIJ", "CLOSE") \
  X(BRIGHTNESS, "Jasność", "Brightness") X(THEME, "Motyw", "Theme") X(DARK, "ciemny", "dark") X(LIGHT, "jasny", "light") \
  X(LANGUAGE, "Język", "Language") X(LAYOUT, "Układ ekranów", "Screen layout") X(RESTORE, "przywróć domyślny", "restore default") \
  X(ENGINE, "silnik", "engine") X(CLUSTER, "zegary", "cluster") X(UP, "OK", "OK") X(DOWN, "brak", "none") \
  X(NO_CARD, "brak karty", "no card") X(LOGGING, "zapis", "logging") X(CARD_FULL, "karta pełna", "card full") \
  X(CARD_ERROR, "błąd karty", "card error") X(VERSION, "wersja", "version") X(SIM, "SYM", "SIM") \
  X(CHOICE, "PARAMETRY", "VALUES") X(PARAMS, "Parametry", "Values") \
  X(N_ON, "włączone: %d z %d", "enabled: %d of %d") X(ON, "włączony", "on") X(OFF, "wyłączony", "off") X(DONE, "GOTOWE", "DONE") \
  X(ON_LIST, "Na liście wyboru", "On the list") X(LIMITS, "Progi", "Limits") X(LIMITS_RESET, "przywróć domyślne", "restore defaults") \
  X(LIMIT_MIN, "Próg dolny (min)", "Lower limit (min)") X(LIMIT_MAX, "Próg górny (max)", "Upper limit (max)") \
  X(LIMIT_ALARM, "Alarm", "Alarm") X(LIMIT_NONE, "brak", "none") \
  X(LIMITS_HELP, "Poniżej min kolor niebieski, od max pomarańczowy, od alarmu czerwony.", \
    "Below min blue, from max orange, from alarm red.") \
  X(NO_LIMITS, "Ten parametr nie ma skali, więc nie ma też progów.", "This value has no scale, so it has no limits.") \
  /* wykres */ \
  X(NOW, "teraz", "now") \
  /* błędy */ \
  X(FAULTS, "BŁĘDY", "FAULTS") X(SCAN, "SKANUJ", "SCAN") X(PRESS_SCAN, "dotknij SKANUJ", "press SCAN") \
  X(SUMMARY, "błędy: %d · moduły: %d", "faults: %d · modules: %d") X(N_FAULTS, "błędy: %d", "faults: %d") X(NO_ANSWER, "brak odp.", "no answer") \
  X(SKIPPED, "pominięty", "skipped") X(FAILED, "błąd", "error") X(HOLD_CLEAR, "KASUJ: trzymaj 2 s", "CLEAR: hold 2 s") \
  X(CLEARING, "kasowanie…", "clearing…") X(CLEAR_FAILED, "NIE SKASOWANO", "NOT CLEARED") \
  X(ACTIVE, "aktywny", "active") X(STORED, "w pamięci", "stored") X(NO_DESCRIPTION, "brak opisu", "no description") \
  X(HIDDEN, "ukryte: %d", "hidden: %d") X(NO_FAULTS, "brak zapisanych błędów", "no faults stored") \
  X(ABS_REASON, "Auto jedzie albo brak prędkości. Odczyt wyłącza ABS i ESP, dlatego jest możliwy tylko na postoju.", \
    "The car is moving or the speed is unknown. Reading turns ABS and ESP off, so it only works at a standstill.") \
  X(MODULE_SILENT, "Moduł nie odpowiada.", "The module does not answer.") \
  X(MODULE_ERROR, "Nie udało się odczytać błędów.", "The faults could not be read.") \
  X(READ_DATA, "ODCZYTAJ DANE", "READ DATA") X(DATA_HINT, "Tylko na postoju, ok. 20 s.", "Only at a standstill, about 20 s.") \
  X(DATA_BUSY, "grupa %d z 255, odczytane: %d", "group %d of 255, read: %d") X(DATA_DONE, "gotowe, odczytane grupy: %d", "done, groups read: %d") \
  X(DATA_MOVING, "przerwane: auto jedzie albo brak prędkości", "stopped: the car is moving or no speed") \
  X(DATA_FAILED, "przerwane, odczytane grupy: %d", "interrupted, groups read: %d") \
  X(NOT_SCANNED, "Jeszcze nie odczytano.", "Not read yet.")

typedef enum {
#define X(id, pl, en) T_##id,
  TEXTS(X)
#undef X
  T_COUNT
} text_id_t;

const char *tr(lang_t l, text_id_t id);
const char *module_name(lang_t l, int module);  // indeks jak w SCAN_ADDR (scan.h)
