#pragma once
#include "Arduino.h"

struct IPAddress {
  uint8_t b[4] = {192, 168, 1, 42};
  uint8_t operator[](int i) const { return b[i]; }
  String toString() const { return "192.168.1.42"; }
};
struct SimWiFi {
  bool isConnected() const { return true; }
  IPAddress localIP() const { return {}; }
};
inline SimWiFi WiFi;
