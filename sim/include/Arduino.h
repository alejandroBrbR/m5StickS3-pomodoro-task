#pragma once
// Minimal Arduino shim so the device UI code can be rendered on a desktop.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using std::max;
using std::min;

template <typename T, typename L, typename H>
T constrain(T v, L lo, H hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Simulated clock, set by the screenshot tool for each frame
extern uint32_t g_simMillis;
inline uint32_t millis() { return g_simMillis; }
inline void delay(uint32_t) {}

class String {
 public:
  String() = default;
  String(const char* s) : s_(s ? s : "") {}
  String(const std::string& s) : s_(s) {}
  String(char c) : s_(1, c) {}
  String(int v) : s_(std::to_string(v)) {}
  String(unsigned v) : s_(std::to_string(v)) {}
  String(long v) : s_(std::to_string(v)) {}
  String(unsigned long v) : s_(std::to_string(v)) {}
  const char* c_str() const { return s_.c_str(); }
  operator const char*() const { return s_.c_str(); }
  size_t length() const { return s_.size(); }
  String substring(size_t a, size_t b) const { return String(s_.substr(a, b - a)); }
  char operator[](size_t i) const { return s_[i]; }
  String& operator+=(const String& o) { s_ += o.s_; return *this; }
  friend String operator+(const String& a, const String& b) { return String(a.s_ + b.s_); }
  friend String operator+(const String& a, const char* b) { return String(a.s_ + b); }
  friend String operator+(const char* a, const String& b) { return String(a + b.s_); }
  long toInt() const { return atol(s_.c_str()); }
  void trim() {}

 private:
  std::string s_;
};
