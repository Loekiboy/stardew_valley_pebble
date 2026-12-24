#include "holidays.h"
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// De landen staan ook in src/pkjs/countries.js, voor de instellingenpagina.

enum { SUN, MON, TUE, WED, THU, FRI, SAT };

typedef enum {
  FIXED_DATE,       // elk jaar op month/day
  FROM_EASTER,      // day dagen na Eerste Paasdag
  WEEKDAY_FROM,     // de eerste weekday op of na month/day
  KINGS_DAY,        // 27 april, of 26 april als de 27e op zondag valt
  ST_BRIGID,        // 1 februari als dat een vrijdag is, anders de eerste maandag
} RuleType;

typedef struct {
  uint8_t type;
  uint8_t month;  // 1-12
  int8_t day;
  uint8_t weekday;
} Rule;

#define ON(month, day) {FIXED_DATE, month, day, 0}
#define EASTER(offset) {FROM_EASTER, 0, offset, 0}
#define FIRST(weekday, month, day) {WEEKDAY_FROM, month, day, weekday}

#define GOOD_FRIDAY EASTER(-2)
#define EASTER_MONDAY EASTER(1)
#define ASCENSION EASTER(39)
#define PENTECOST EASTER(49)
#define PENTECOST_MONDAY EASTER(50)
#define CORPUS_CHRISTI EASTER(60)
#define EPIPHANY ON(1, 6)
#define LABOUR_DAY ON(5, 1)
#define ASSUMPTION ON(8, 15)
#define ALL_SAINTS ON(11, 1)
#define IMMACULATE_CONCEPTION ON(12, 8)
#define CHRISTMAS_EVE ON(12, 24)
#define SECOND_CHRISTMAS_DAY ON(12, 26)

// Geldt voor alle landen
static const Rule COMMON[] = {
  ON(1, 1), EASTER(0), ON(12, 25),
};

static const Rule AT[] = {
  EPIPHANY, EASTER_MONDAY, LABOUR_DAY, ASCENSION, PENTECOST_MONDAY, CORPUS_CHRISTI, ASSUMPTION,
  ON(10, 26), ALL_SAINTS, IMMACULATE_CONCEPTION, SECOND_CHRISTMAS_DAY,
};
static const Rule AU[] = {
  ON(1, 26), GOOD_FRIDAY, EASTER_MONDAY, ON(4, 25), SECOND_CHRISTMAS_DAY,
};
static const Rule BE[] = {
  EASTER_MONDAY, LABOUR_DAY, ASCENSION, PENTECOST, PENTECOST_MONDAY, ON(7, 21), ASSUMPTION,
  ALL_SAINTS, ON(11, 11),
};
static const Rule CA[] = {
  GOOD_FRIDAY, FIRST(MON, 5, 18), ON(7, 1), FIRST(MON, 9, 1), ON(9, 30), FIRST(MON, 10, 8),
  ON(11, 11), SECOND_CHRISTMAS_DAY,
};
static const Rule CH[] = {
  ASCENSION, ON(8, 1),
};
static const Rule CZ[] = {
  GOOD_FRIDAY, EASTER_MONDAY, LABOUR_DAY, ON(5, 8), ON(7, 5), ON(7, 6), ON(9, 28), ON(10, 28),
  ON(11, 17), CHRISTMAS_EVE, SECOND_CHRISTMAS_DAY,
};
static const Rule DE[] = {
  GOOD_FRIDAY, EASTER_MONDAY, LABOUR_DAY, ASCENSION, PENTECOST_MONDAY, ON(10, 3),
  SECOND_CHRISTMAS_DAY,
};
static const Rule DK[] = {
  EASTER(-3), GOOD_FRIDAY, EASTER_MONDAY, ASCENSION, PENTECOST, PENTECOST_MONDAY,
  SECOND_CHRISTMAS_DAY,
};
static const Rule ES[] = {
  EPIPHANY, GOOD_FRIDAY, LABOUR_DAY, ASSUMPTION, ON(10, 12), ALL_SAINTS, ON(12, 6),
  IMMACULATE_CONCEPTION,
};
static const Rule FI[] = {
  EPIPHANY, GOOD_FRIDAY, EASTER_MONDAY, LABOUR_DAY, ASCENSION, PENTECOST, FIRST(FRI, 6, 19),
  FIRST(SAT, 6, 20), FIRST(SAT, 10, 31), ON(12, 6), CHRISTMAS_EVE, SECOND_CHRISTMAS_DAY,
};
static const Rule FR[] = {
  EASTER_MONDAY, LABOUR_DAY, ON(5, 8), ASCENSION, PENTECOST_MONDAY, ON(7, 14), ASSUMPTION,
  ALL_SAINTS, ON(11, 11),
};
static const Rule GB[] = {  // Engeland en Wales
  GOOD_FRIDAY, EASTER_MONDAY, FIRST(MON, 5, 1), FIRST(MON, 5, 25), FIRST(MON, 8, 25),
  SECOND_CHRISTMAS_DAY,
};
static const Rule IE[] = {
  {ST_BRIGID, 0, 0, 0}, ON(3, 17), EASTER_MONDAY, FIRST(MON, 5, 1), FIRST(MON, 6, 1),
  FIRST(MON, 8, 1), FIRST(MON, 10, 25), SECOND_CHRISTMAS_DAY,
};
static const Rule IT[] = {
  EPIPHANY, EASTER_MONDAY, ON(4, 25), LABOUR_DAY, ON(6, 2), ASSUMPTION, ON(10, 4), ALL_SAINTS,
  IMMACULATE_CONCEPTION, SECOND_CHRISTMAS_DAY,
};
static const Rule LU[] = {
  EASTER_MONDAY, LABOUR_DAY, ON(5, 9), ASCENSION, PENTECOST_MONDAY, ON(6, 23), ASSUMPTION,
  ALL_SAINTS, SECOND_CHRISTMAS_DAY,
};
static const Rule NL[] = {
  GOOD_FRIDAY, EASTER_MONDAY, {KINGS_DAY, 0, 0, 0}, ON(5, 5), ASCENSION, PENTECOST,
  PENTECOST_MONDAY, SECOND_CHRISTMAS_DAY,
};
static const Rule NO[] = {
  EASTER(-3), GOOD_FRIDAY, EASTER_MONDAY, LABOUR_DAY, ON(5, 17), ASCENSION, PENTECOST,
  PENTECOST_MONDAY, SECOND_CHRISTMAS_DAY,
};
static const Rule PL[] = {
  EPIPHANY, EASTER_MONDAY, LABOUR_DAY, ON(5, 3), PENTECOST, CORPUS_CHRISTI, ASSUMPTION,
  ALL_SAINTS, ON(11, 11), CHRISTMAS_EVE, SECOND_CHRISTMAS_DAY,
};
static const Rule PT[] = {
  GOOD_FRIDAY, ON(4, 25), LABOUR_DAY, CORPUS_CHRISTI, ON(6, 10), ASSUMPTION, ON(10, 5),
  ALL_SAINTS, ON(12, 1), IMMACULATE_CONCEPTION,
};
static const Rule SE[] = {
  EPIPHANY, GOOD_FRIDAY, EASTER_MONDAY, LABOUR_DAY, ASCENSION, PENTECOST, ON(6, 6),
  FIRST(SAT, 6, 20), FIRST(SAT, 10, 31), SECOND_CHRISTMAS_DAY,
};
static const Rule US[] = {
  FIRST(MON, 1, 15), FIRST(MON, 2, 15), FIRST(MON, 5, 25), ON(6, 19), ON(7, 4), FIRST(MON, 9, 1),
  FIRST(MON, 10, 8), ON(11, 11), FIRST(THU, 11, 22),
};

typedef struct {
  char code[3];
  uint8_t count;
  const Rule *rules;
} Country;

#define COUNTRY(code) {#code, sizeof(code) / sizeof(code[0]), code}

static const Country COUNTRIES[] = {
  COUNTRY(AT), COUNTRY(AU), COUNTRY(BE), COUNTRY(CA), COUNTRY(CH), COUNTRY(CZ), COUNTRY(DE),
  COUNTRY(DK), COUNTRY(ES), COUNTRY(FI), COUNTRY(FR), COUNTRY(GB), COUNTRY(IE), COUNTRY(IT),
  COUNTRY(LU), COUNTRY(NL), COUNTRY(NO), COUNTRY(PL), COUNTRY(PT), COUNTRY(SE), COUNTRY(US),
};

static const Country *find_country(const char *code) {
  for (size_t i = 0; i < sizeof(COUNTRIES) / sizeof(COUNTRIES[0]); i++) {
    if (strcmp(COUNTRIES[i].code, code) == 0) return &COUNTRIES[i];
  }
  return NULL;
}

static bool is_leap_year(int year) {
  return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

// Dag van het jaar, 1 januari = 0. month is 1-12.
static int day_of_year(int year, int month, int day) {
  static const int DAYS_BEFORE[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
  return DAYS_BEFORE[month - 1] + day - 1 + (month > 2 && is_leap_year(year) ? 1 : 0);
}

// Eerste Paasdag als dag van het jaar (Meeus/Jones/Butcher algoritme)
static int easter_day_of_year(int year) {
  int a = year % 19;
  int b = year / 100;
  int c = year % 100;
  int d = b / 4;
  int e = b % 4;
  int f = (b + 8) / 25;
  int g = (b - f + 1) / 3;
  int h = (19 * a + b - d - g + 15) % 30;
  int i = c / 4;
  int k = c % 4;
  int L = (32 + 2 * e + 2 * i - h - k) % 7;
  int m = (a + 11 * h + 22 * L) / 451;
  int n = h + L - 7 * m + 114;
  return day_of_year(year, n / 31, n % 31 + 1);
}

// Pasen is altijd een zondag, dus daaruit volgt de weekdag van elke dag in dat jaar
static int weekday_of(int day, int easter) {
  return ((day - easter) % 7 + 7) % 7;
}

static int first_weekday_from(int day, int weekday, int easter) {
  return day + (weekday - weekday_of(day, easter) + 7) % 7;
}

// Op welke dag van het jaar valt deze feestdag?
static int holiday_day_of_year(const Rule *rule, int year, int easter) {
  switch (rule->type) {
    case FROM_EASTER:
      return easter + rule->day;
    case WEEKDAY_FROM:
      return first_weekday_from(day_of_year(year, rule->month, rule->day), rule->weekday, easter);
    case KINGS_DAY: {
      int april_27 = day_of_year(year, 4, 27);
      return weekday_of(april_27, easter) == SUN ? april_27 - 1 : april_27;
    }
    case ST_BRIGID: {
      int february_1 = day_of_year(year, 2, 1);
      return weekday_of(february_1, easter) == FRI ? february_1
                                                   : first_weekday_from(february_1, MON, easter);
    }
    default:
      return day_of_year(year, rule->month, rule->day);
  }
}

static bool matches_any(const Rule *rules, size_t count, int year, int today) {
  int easter = easter_day_of_year(year);
  for (size_t i = 0; i < count; i++) {
    if (holiday_day_of_year(&rules[i], year, easter) == today) return true;
  }
  return false;
}

bool is_known_country(const char *country) {
  return find_country(country) != NULL;
}

bool is_holiday(const char *country, int year, int month, int day) {
  int today = day_of_year(year, month + 1, day);
  if (matches_any(COMMON, sizeof(COMMON) / sizeof(COMMON[0]), year, today)) return true;

  const Country *found = find_country(country);
  return found != NULL && matches_any(found->rules, found->count, year, today);
}
