// A small stand-in for the ESP32 Arduino core, so test_bridge.cpp can run src/main.cpp on a computer.
// The String, Stream and WebServer code is the real one from the installed framework; the clock,
// pins, flash, radio and network below are fakes that the tests look into.
#pragma once
#define Arduino_h  // the framework's own files look for these guards, and skip their real headers
#define HAL_ESP32_HAL_H_
#define __ARDUHAL_LOG_H__
#define PGMSPACE_INCLUDE
#define SET_LOOP_TASK_STACK_SIZE(size) static_assert(size > 8192, "")
#include <algorithm>
#include <cctype>
#include <climits>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "pgmspace.h"
#include "esp32-hal-log.h"
#include "stdlib_noniso.h"
extern "C" {  // newlib has these, a computer's C library doesn't
inline char* utoa(unsigned v, char* s, int base) { snprintf(s, 33, base == 16 ? "%x" : "%u", v); return s; }
inline char* itoa(int v, char* s, int base) { if (base == 16) return utoa(static_cast<unsigned>(v), s, base); snprintf(s, 33, "%d", v); return s; }
}
#include "WString.h"
#include "Stream.h"
#include "IPAddress.h"

using std::isnan;
using std::max;
using std::min;
typedef uint8_t byte;
typedef bool boolean;
#define constrain(v, lo, hi) ((v) < (lo) ? (lo) : ((v) > (hi) ? (hi) : (v)))
#define IRAM_ATTR
#define RTC_NOINIT_ATTR
#define HIGH 1
#define LOW 0
#define INPUT 1
#define OUTPUT 3
#define CHANGE 3
#define digitalPinToInterrupt(p) (p)

namespace fake {
inline uint64_t us = 1000000;              // the clock: moves when the firmware waits
inline std::function<void(int pin, int level, uint32_t us)> onPulse;  // a level held on a pin
inline std::map<int, int> level;
inline int lastPin = -1;
inline void hold(uint32_t t) { us += t; if (onPulse && lastPin >= 0) onPulse(lastPin, level[lastPin], t); }
}  // namespace fake

inline uint32_t millis() { return static_cast<uint32_t>(fake::us / 1000); }
inline uint32_t micros() { return static_cast<uint32_t>(fake::us); }
inline void delay(uint32_t ms) { fake::hold(ms * 1000); }
inline void delayMicroseconds(uint32_t t) { fake::hold(t); }
inline void yield() { fake::us += 100; }
inline void pinMode(int, int) {}
inline void digitalWrite(int pin, int v) { fake::lastPin = pin; fake::level[pin] = v; }
inline int digitalRead(int pin) { return fake::level[pin]; }
template <class F> void attachInterrupt(int, F, int) {}
inline void detachInterrupt(int) {}
inline uint32_t esp_random() { return static_cast<uint32_t>(rand()); }
inline void esp_fill_random(void* p, size_t n) { for (size_t k = 0; k < n; ++k) static_cast<uint8_t*>(p)[k] = static_cast<uint8_t>(rand()); }
inline void configTzTime(const char*, const char*, const char*) {}

struct FakeSerial {
  void begin(int) {}
  void println() {}
  int available() { return 0; }
  int read() { return -1; }
  size_t write(const uint8_t*, size_t n) { return n; }
  void printf(const char* f, ...) {
    if (!getenv("VERBOSE")) return;
    va_list ap; va_start(ap, f); vprintf(f, ap); va_end(ap);
  }
};
inline FakeSerial Serial;

struct FakeEsp {
  bool restarted = false;
  uint32_t getFreeHeap() { return 200000; }
  uint32_t getMaxAllocHeap() { return 100000; }
  uint64_t getEfuseMac() { return 0x0000AABBCCDDEEFFull; }
  void restart() { restarted = true; }
};
inline FakeEsp ESP;
