#pragma once
// Stand-in for M5Unified: just the display types and the bits ui.cpp touches.
#include <M5GFX.h>

#include "Arduino.h"

struct SimPower {
  int getBatteryLevel() const { return 72; }
  bool isCharging() const { return false; }
};
struct SimM5 {
  M5GFX Display;
  SimPower Power;
};
extern SimM5 M5;
