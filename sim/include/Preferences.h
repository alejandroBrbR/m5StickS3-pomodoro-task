#pragma once
// In-memory Preferences shim (nothing is persisted).
#include <map>
#include <string>
#include <vector>

#include "Arduino.h"

class Preferences {
 public:
  bool begin(const char*, bool) { return true; }
  uint32_t getUInt(const char* k, uint32_t def) { auto it = u_.find(k); return it == u_.end() ? def : it->second; }
  size_t putUInt(const char* k, uint32_t v) { u_[k] = v; return 4; }
  size_t getBytesLength(const char* k) { auto it = b_.find(k); return it == b_.end() ? 0 : it->second.size(); }
  size_t getBytes(const char* k, void* buf, size_t len) {
    auto it = b_.find(k);
    if (it == b_.end()) return 0;
    size_t n = std::min(len, it->second.size());
    memcpy(buf, it->second.data(), n);
    return n;
  }
  size_t putBytes(const char* k, const void* buf, size_t len) {
    auto p = static_cast<const uint8_t*>(buf);
    b_[k] = std::vector<uint8_t>(p, p + len);
    return len;
  }
  bool remove(const char* k) { u_.erase(k); return b_.erase(k) > 0; }
  bool clear() { u_.clear(); b_.clear(); return true; }

 private:
  std::map<std::string, uint32_t> u_;
  std::map<std::string, std::vector<uint8_t>> b_;
};
