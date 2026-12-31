#pragma once
#include "Arduino.h"
struct Preferences {
  static inline std::map<std::string, std::string> kv;
  bool begin(const char*, bool) { return true; }
  bool isKey(const char* k) { return kv.count(k); }
  String getString(const char* k, const char* d) { return kv.count(k) ? String(kv[k].c_str()) : String(d); }
  size_t putString(const char* k, const String& v) {
    if (v.length() >= 4000) return 0;  // the real limit of one saved string, with its end marker
    kv[k] = v.c_str(); return v.length();
  }
  uint32_t getUInt(const char* k, uint32_t d) { return kv.count(k) ? std::stoul(kv[k]) : d; }
  void putUInt(const char* k, uint32_t v) { kv[k] = std::to_string(v); }
  uint16_t getUShort(const char* k, uint16_t d) { return static_cast<uint16_t>(getUInt(k, d)); }
  void putUShort(const char* k, uint16_t v) { putUInt(k, v); }
  bool getBool(const char* k, bool d) { return getUInt(k, d); }
  void putBool(const char* k, bool v) { putUInt(k, v); }
};
