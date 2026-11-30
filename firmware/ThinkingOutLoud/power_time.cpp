// Battery level from the board's divider on GPIO8, and the clock: the PCF85063 chip keeps time with Wi-Fi off,
// NTP corrects it whenever the pendant is online.
#include "app.h"
#include "config.h"
#include "BAT_Driver.h"
#include "RTC_PCF85063.h"
#include <time.h>
#include <sys/time.h>

static float vEma = 0;

void pw_init() { BAT_Init(); vEma = BAT_Get_Volts(); }

float pw_volts() {
  float v = BAT_Get_Volts();
  vEma = vEma < 1 ? v : vEma * 0.9f + v * 0.1f;     // smooth out the jumps while the radio is busy
  return vEma;
}

// LiPo voltage → rough percent (resting cell)
int pw_percent() {
  static const float V[] = { 3.30f, 3.50f, 3.60f, 3.70f, 3.75f, 3.80f, 3.85f, 3.92f, 4.00f, 4.08f, 4.20f };
  static const int   P[] = { 0,     5,     10,    20,    30,    40,    50,    60,    75,    90,    100 };
  float v = pw_volts();
  if (v <= V[0]) return 0;
  for (int i = 1; i < 11; i++) if (v <= V[i]) return P[i - 1] + (int)((v - V[i - 1]) / (V[i] - V[i - 1]) * (P[i] - P[i - 1]));
  return 100;
}

static bool timeOk = false;
bool time_valid() { return timeOk; }
bool local_now(struct tm* t) { if (!timeOk) return false; time_t now = time(nullptr); localtime_r(&now, t); return t->tm_year > 123; }

// The RTC keeps local time
void time_from_rtc() {
  setenv("TZ", TOL_TIMEZONE, 1); tzset();
  datetime_t d; PCF85063_Read_Time(&d);
  if (d.year < 2025 || d.month < 1 || d.month > 12) return;
  struct tm t = {}; t.tm_year = d.year - 1900; t.tm_mon = d.month - 1; t.tm_mday = d.day;
  t.tm_hour = d.hour; t.tm_min = d.minute; t.tm_sec = d.second; t.tm_isdst = -1;
  time_t s = mktime(&t); struct timeval tv = { s, 0 }; settimeofday(&tv, nullptr);
  timeOk = true;
}

void time_to_rtc() {
  time_t now = time(nullptr); struct tm t; localtime_r(&now, &t);
  if (t.tm_year < 125) return;
  datetime_t d; d.year = t.tm_year + 1900; d.month = t.tm_mon + 1; d.day = t.tm_mday; d.dotw = t.tm_wday;
  d.hour = t.tm_hour; d.minute = t.tm_min; d.second = t.tm_sec;
  PCF85063_Set_All(d);
  timeOk = true;
}
