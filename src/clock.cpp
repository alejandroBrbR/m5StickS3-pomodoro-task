#include "clock.h"

#include <M5Unified.h>
#include <esp_sntp.h>
#include <sys/time.h>
#include <time.h>

#include "config.h"
#include "storage.h"

namespace clockx {

static bool rtcWritten = false;
static bool wasValid = false;
static int32_t offlineDay = 0;  // last day counted while the date was unknown
static char tz[24] = TZ_INFO;
static volatile uint32_t syncs = 0;

static void onNtpSync(struct timeval*) {
  syncs++;
  rtcWritten = false;  // loop() copies the fresh time to the RTC
}

// POSIX TZ from the browser offset: JS gives minutes west of UTC, which is
// the same sign POSIX uses ("LOC6" = UTC-6, "LOC-5:30" = UTC+5:30).
static void applyTz() {
  const auto& s = store::settings;
  if (s.tzSet) {
    int a = abs(s.tzMin);
    snprintf(tz, sizeof(tz), "LOC%s%d:%02d", s.tzMin < 0 ? "-" : "", a / 60, a % 60);
  } else {
    snprintf(tz, sizeof(tz), "%s", TZ_INFO);
  }
  setenv("TZ", tz, 1);
  tzset();
}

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
  applyTz();
  sntp_set_time_sync_notification_cb(onNtpSync);
  if (M5.Rtc.isEnabled()) {
    // The RTC stores UTC. A real date (2024+) is used as is; anything else
    // means it was never set, so it keeps counting from 2000-01-01.
    auto dt = M5.Rtc.getDateTime();
    bool sane = dt.date.year >= 2000 && dt.date.year <= 2099 && dt.date.month >= 1 && dt.date.month <= 12 &&
                dt.date.date >= 1 && dt.date.date <= 31 && dt.time.hours < 24 && dt.time.minutes < 60;
    if (!sane) {
      m5::rtc_datetime_t start;
      start.date = {2000, 1, 1, 6};
      start.time = {0, 0, 0};
      M5.Rtc.setDateTime(start);
      dt = start;
    }
    time_t epoch = (time_t)daysFromCivil(dt.date.year, dt.date.month, dt.date.date) * 86400 +
                   dt.time.hours * 3600 + dt.time.minutes * 60 + dt.time.seconds;
    timeval tv = {epoch, 0};
    settimeofday(&tv, nullptr);
    rtcWritten = valid();
  }
  wasValid = valid();
}

void startNtp() {
  rtcWritten = false;
  configTzTime(tz, "pool.ntp.org", "time.google.com");
}

void stopNtp() {
  if (sntp_enabled()) sntp_stop();
}

uint32_t ntpSyncs() { return syncs; }

void setFromBrowser(int64_t epochMs, int tzMin) {
  if (epochMs < 1700000000000LL) return;
  auto& s = store::settings;
  if (!s.tzSet || s.tzMin != tzMin) {
    s.tzMin = tzMin;
    s.tzSet = 1;
    store::saveSettings();
    applyTz();
  }
  timeval tv = {(time_t)(epochMs / 1000), (suseconds_t)((epochMs % 1000) * 1000)};
  settimeofday(&tv, nullptr);
  rtcWritten = false;  // loop() writes it to the RTC
}

void loop() {
  if (!valid()) {
    offlineDay = today();
    return;
  }
  if (!wasValid) {
    // The real date just arrived: move the days counted offline to real dates
    wasValid = true;
    if (offlineDay > 0) store::shiftOfflineDays(today() - offlineDay);
  }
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
  if (!valid()) return max<int32_t>(1, time(nullptr) / 86400);  // offline count (UTC days)
  time_t now = time(nullptr);
  struct tm lt;
  localtime_r(&now, &lt);
  return daysFromCivil(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday);
}

}  // namespace clockx
