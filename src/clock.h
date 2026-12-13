#pragma once
#include <Arduino.h>

namespace clockx {

// Without a real date (no NTP, RTC never set) days are still counted from the
// RTC as it runs, starting at 2000-01-01, so tasks and the heatmap work
// offline. When the real date arrives those days are moved to real dates.
void begin();          // loads time from the RTC (if present) and sets the time zone
void startNtp();       // call once WiFi is up
void stopNtp();        // call before WiFi goes down
uint32_t ntpSyncs();   // how many times NTP has set the clock
void loop();           // writes NTP time to the RTC once synced
bool valid();          // do we know the real date?
int32_t today();       // days since 1970 in local time (an offline day count if !valid)
void setFromBrowser(int64_t epochMs, int tzMin);  // time and UTC offset from a browser
int weekday(int32_t day);  // 0 = Sunday
void civil(int32_t day, int& y, int& m, int& d);

}  // namespace clockx
