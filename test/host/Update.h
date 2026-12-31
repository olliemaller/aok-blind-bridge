#pragma once
#include "Arduino.h"
#define UPDATE_SIZE_UNKNOWN 0xFFFFFFFF
struct FakeUpdate {
  bool running = false, activated = false, err = false;
  std::string data;
  bool begin(uint32_t) { running = true; activated = err = false; data.clear(); return true; }
  size_t write(uint8_t* b, size_t n) { if (!running) return 0; data.append(reinterpret_cast<char*>(b), n); return n; }
  bool end(bool) { if (!running) return false; running = false; return activated = true; }
  void abort() { running = false; err = true; }
  bool hasError() { return err; }
  const char* errorString() { return err ? "Aborted" : "No Error"; }
};
inline FakeUpdate Update;
