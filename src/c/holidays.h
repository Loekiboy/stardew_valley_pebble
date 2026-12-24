#pragma once
#include <stdbool.h>

#define DEFAULT_COUNTRY "US"

// Kennen we de feestdagen van dit land? country is een ISO-landcode, zoals "NL".
bool is_known_country(const char *country);

// Is dit een landelijke feestdag in dit land? month is 0-11, zoals in struct tm.
bool is_holiday(const char *country, int year, int month, int day);
