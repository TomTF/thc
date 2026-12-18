// Ersatz für ESP32 Preferences (NVS) im PC-Test: liefert immer die Standardwerte.
#pragma once
#include <cstdint>
class Preferences {
 public:
  bool begin(const char*, bool) { return true; }
  void end() {}
  float getFloat(const char*, float d) { return d; }
  uint32_t getUInt(const char*, uint32_t d) { return d; }
  void putFloat(const char*, float) {}
  void putUInt(const char*, uint32_t) {}
};
