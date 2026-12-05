#pragma once
#include "Arduino.h"

struct SimIP {
  String toString() const { return "192.168.1.42"; }
};
struct SimWiFi {
  bool isConnected() const { return true; }
  SimIP localIP() const { return {}; }
};
inline SimWiFi WiFi;
