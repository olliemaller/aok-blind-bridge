// Which release build this is, so "Check for updates" fetches this board's OTA file.
// Header-only and free of Arduino so the host tests can check it.
#pragma once

#include <string>

namespace aok {

// The asset suffix release.yml and tools/package.sh use: aok-blind-bridge[-<variant>]-ota.bin.
#if defined(USE_ETH)
constexpr const char* kVariant = "eth";
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
constexpr const char* kVariant = "s3";
#else
constexpr const char* kVariant = "";
#endif

// The update manifest's key for a variant's OTA file: "ota", "ota_s3" or "ota_eth".
inline std::string otaKey(const std::string& variant = kVariant) {
  return variant.empty() ? "ota" : "ota_" + variant;
}

// The OTA file a variant's key points at in the manifest.
inline std::string otaAsset(const std::string& variant = kVariant) {
  return variant.empty() ? "aok-blind-bridge-ota.bin" : "aok-blind-bridge-" + variant + "-ota.bin";
}

}  // namespace aok
