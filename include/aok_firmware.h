// Checks an uploaded firmware image: made for this chip, by this project, for this board.
// Header-only and free of Arduino so the host tests can check it.
//
// This stops the wrong file, not someone who edits a file on purpose: images aren't signed.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

#include "aok_variant.h"

namespace aok {

#if defined(CONFIG_IDF_TARGET_ESP32S3)
constexpr uint8_t kChipId = 9;  // esp_chip_id_t, bytes 12-13 of an app image
#else
constexpr uint8_t kChipId = 0;
#endif

// Every build carries this, so the next bridge can tell which board it's for. (Up to the ":" it's
// also what the check looks for, so the name is in the image only once.)
#if defined(USE_ETH)
constexpr char kBuildMark[] = "aok-blind-bridge build:ota_eth;";
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
constexpr char kBuildMark[] = "aok-blind-bridge build:ota_s3;";
#else
constexpr char kBuildMark[] = "aok-blind-bridge build:ota;";
#endif
constexpr size_t kBuildMarkName = 23;  // length of "aok-blind-bridge build:"

class ImageCheck {
 public:
  void feed(const uint8_t* data, size_t n) {
    for (size_t k = 0; k < n; ++k, ++size_) {
      const char c = static_cast<char>(data[k]);
      if (size_ < sizeof(head_)) head_[size_] = data[k];
      if (nameDone_) {
        if (c == ';') keyDone_ = true;
        else if (!keyDone_ && key_.size() < 12) key_ += c;
        if (keyDone_) nameDone_ = false;
      } else if (!keyDone_) {
        nameDone_ = find(kBuildMark, kBuildMarkName, nameAt_, c);
      }
      project_ = project_ || find(kProjectUrl, sizeof(kProjectUrl) - 1, urlAt_, c);
      ethernet_ = ethernet_ || find(kOldEthernet, sizeof(kOldEthernet) - 1, ethAt_, c);
    }
  }

  // Why this image can't be used, or nullptr. Can be asked at any time; `complete` once it's all in.
  const char* problem(bool complete) const {
    if (size_ && head_[0] != 0xE9) return kNotApp;
    // Bootloaders start the same way; only an app has its description (magic 0xABCD5432) at byte 32.
    if (size_ >= sizeof(head_) && (head_[32] != 0x32 || head_[33] != 0x54 || head_[34] != 0xCD || head_[35] != 0xAB)) return kNotApp;
    if (size_ >= sizeof(head_) && (head_[12] != kChipId || head_[13])) return "that firmware is for another chip: use the file for this board";
    if (!complete) return nullptr;
    if (size_ < sizeof(head_)) return kNotApp;
    if (keyDone_) return key_ == otaKey() ? nullptr : kOtherBoard;
    // Up to 1.11 there was no build mark; those can still be installed.
    if (!project_) return "that firmware isn't for this bridge";
    return ethernet_ == (otaKey() == "ota_eth") ? nullptr : kOtherBoard;
  }

 private:
  static constexpr char kProjectUrl[] = "https://github.com/olliemaller/aok-blind-bridge";
  static constexpr char kOldEthernet[] = "Ethernet up, IP";  // only in the WT32-ETH01 builds
  static constexpr const char* kNotApp = "that file isn't ESP32 firmware (use the -ota.bin from the release, not the -full or -factory image)";
  static constexpr const char* kOtherBoard = "that firmware is for another board: use the file for this one";

  static bool find(const char* text, size_t length, size_t& at, char c) {
    at = c == text[at] ? at + 1 : c == text[0];
    if (at < length) return false;
    at = 0;
    return true;
  }

  uint8_t head_[36] = {};
  size_t size_ = 0, nameAt_ = 0, urlAt_ = 0, ethAt_ = 0;
  bool nameDone_ = false, keyDone_ = false, project_ = false, ethernet_ = false;
  std::string key_;
};

}  // namespace aok
