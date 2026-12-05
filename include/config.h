#pragma once

// POSIX time zone (Mexico City). List: https://github.com/nayarsystems/posix_tz_db
#define TZ_INFO "CST6"

#define MDNS_NAME "pomodoro"

// Defaults (can be changed from the web UI and are saved to NVS)
#define DEFAULT_WORK_MIN   25
#define DEFAULT_SHORT_MIN  5
#define DEFAULT_LONG_MIN   15
#define DEFAULT_LONG_EVERY 4

// Hourglass gestures (IMU): seconds of timer changed per second of...
#define FLIP_ADD_SEC_PER_SEC           1  // ...holding it fully upside down (adds)
#define FLIP_SHAKE_ADD_SEC_PER_SEC     5  // ...shaking it upside down or face down (adds)
#define FLIP_SHAKE_REMOVE_SEC_PER_SEC  5  // ...shaking it upright (removes), gently
#define FLIP_SHAKE_REMOVE_MAX_MULT     4  // a hard shake removes up to this many times more
#define FLIP_MAX_MIN                  99  // the timer never goes above this

#if __has_include("secrets.h")
#include "secrets.h"
#else
#define WIFI_SSID ""
#define WIFI_PASS ""
#endif
