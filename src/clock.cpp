#include "clock.h"

#include <M5Unified.h>
#include <sys/time.h>
#include <time.h>

#include "config.h"
#include "storage.h"

namespace clockx {

static bool rtcWritten = false;

// Howard Hinnant's civil date algorithms
static int32_t daysFromCivil(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (int32_t)doe - 719468;
}

void civil(int32_t z, int& y, int& m, int& d) {
  z += 719468;
  const int era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = (unsigned)(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  y = (int)yoe + era * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  d = doy - (153 * mp + 2) / 5 + 1;
  m = mp < 10 ? mp + 3 : mp - 9;
  y += (m <= 2);
}

int weekday(int32_t day) { return (int)(((day % 7) + 11) % 7); }  // 1970-01-01 was a Thursday

bool valid() {
  time_t now = time(nullptr);
  return now > 1700000000;  // > nov 2023
}

void begin() {
  setenv("TZ", TZ_INFO, 1);
  tzset();
  if (M5.Rtc.isEnabled()) {
    auto dt = M5.Rtc.getDateTime();
    if (dt.date.year >= 2024) {
      // The RTC stores UTC
      struct tm t = {};
      t.tm_year = dt.date.year - 1900;
      t.tm_mon = dt.date.month - 1;
      t.tm_mday = dt.date.date;
      t.tm_hour = dt.time.hours;
      t.tm_min = dt.time.minutes;
      t.tm_sec = dt.time.seconds;
      time_t epoch = (time_t)daysFromCivil(dt.date.year, dt.date.month, dt.date.date) * 86400 +
                     t.tm_hour * 3600 + t.tm_min * 60 + t.tm_sec;
      timeval tv = {epoch, 0};
      settimeofday(&tv, nullptr);
      rtcWritten = true;
    }
  }
}

void startNtp() {
  rtcWritten = false;
  configTzTime(TZ_INFO, "pool.ntp.org", "time.google.com");
}

void loop() {
  if (!valid()) return;
  int32_t d = today();
  if (d != store::settings.lastKnownDay) {
    store::settings.lastKnownDay = d;
    store::saveSettings();
  }
  if (!rtcWritten && M5.Rtc.isEnabled()) {
    time_t now = time(nullptr);
    struct tm utc;
    gmtime_r(&now, &utc);
    M5.Rtc.setDateTime(&utc);
    rtcWritten = true;
  }
}

int32_t today() {
  if (!valid()) return store::settings.lastKnownDay;
  time_t now = time(nullptr);
  struct tm lt;
  localtime_r(&now, &lt);
  return daysFromCivil(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday);
}

}  // namespace clockx
