#pragma once

// POSIX time zone (Mexico City). List: https://github.com/nayarsystems/posix_tz_db
#define TZ_INFO "CST6"

#define MDNS_NAME "pomodoro"

// Defaults (can be changed from the web UI and are saved to NVS)
#define DEFAULT_WORK_MIN   25
#define DEFAULT_SHORT_MIN  5
#define DEFAULT_LONG_MIN   15
#define DEFAULT_LONG_EVERY 4

#if __has_include("secrets.h")
#include "secrets.h"
#else
#define WIFI_SSID ""
#define WIFI_PASS ""
#endif
