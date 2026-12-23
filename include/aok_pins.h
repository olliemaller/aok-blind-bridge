// Which GPIOs the radio and LED can use on this board. A wrong one can stop the bridge from
// starting (the flash chip's pins) or take its network away (the Ethernet chip's pins).
// Header-only and free of Arduino so the host tests can check it.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace aok {

inline bool pinExists(int pin) {
#if defined(CONFIG_IDF_TARGET_ESP32S3)
  return pin >= 0 && pin <= 48 && !(pin >= 22 && pin <= 32);  // 22-25 don't exist, 26-32 are the flash chip's
#else
  if (pin < 0 || pin > 39 || (pin >= 6 && pin <= 11) || pin == 20 || pin == 24 || (pin >= 28 && pin <= 31)) return false;
#if defined(USE_ETH)
  for (int used : {0, 16, 18, 19, 21, 22, 23, 25, 26, 27}) if (pin == used) return false;  // the LAN8720
#endif
  return true;
#endif
}

inline bool pinCanOutput(int pin) {
#if defined(CONFIG_IDF_TARGET_ESP32S3)
  return pinExists(pin);
#else
  return pinExists(pin) && pin < 34;  // 34-39 only read
#endif
}

struct PinUse { const char* name; int pin; bool output; };

// What's wrong with a set of pins, or an empty string. -1 is only for an LED that isn't there.
inline std::string pinsProblem(const PinUse* pins, size_t count) {
  for (size_t k = 0; k < count; ++k) {
    const PinUse& p = pins[k];
    if (p.pin == -1 && std::string(p.name) == "LED") continue;
    if (!pinExists(p.pin)) return std::string(p.name) + ": GPIO " + std::to_string(p.pin) + " can't be used on this board";
    if (p.output && !pinCanOutput(p.pin)) return std::string(p.name) + ": GPIO " + std::to_string(p.pin) + " is input only";
    for (size_t j = 0; j < k; ++j)
      if (pins[j].pin == p.pin) return std::string(p.name) + " and " + pins[j].name + " are both on GPIO " + std::to_string(p.pin);
  }
  return "";
}

// The bands the CC1101 radio can tune to.
inline bool mhzValid(float mhz) { return (mhz >= 300 && mhz <= 348) || (mhz >= 387 && mhz <= 464) || (mhz >= 779 && mhz <= 928); }

}  // namespace aok
