#pragma once
#include <Arduino.h>

namespace clockx {

void begin();          // loads time from the RTC (if present) and sets the time zone
void startNtp();       // call once WiFi is up
void loop();           // writes NTP time to the RTC once synced
bool valid();          // do we have a reliable date?
int32_t today();       // days since 1970 in local time (or last known day)
int weekday(int32_t day);  // 0 = Sunday
void civil(int32_t day, int& y, int& m, int& d);

}  // namespace clockx
