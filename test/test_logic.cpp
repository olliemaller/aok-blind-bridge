// Host test for drift correction and the extra host names: g++ -std=c++17 -I include test/test_logic.cpp
#include <cstdio>
#include <string>

#include "aok_drift.h"
#include "aok_firmware.h"
#include "aok_hold.h"
#include "aok_request.h"
#include "aok_hosts.h"
#include "aok_pairing.h"
#include "aok_pins.h"
#include "aok_variant.h"

#include <fstream>
#include <sstream>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

int main() {
  using aok::Resync;
  // off, or not enough part-way moves yet
  CHECK(aok::resyncPlan(50, 0, 0, true) == Resync::None);
  CHECK(aok::resyncPlan(9, 10, 0, true) == Resync::None);
  // due: a move to an end waits the full time; a middle target only goes via an end when enabled
  CHECK(aok::resyncPlan(10, 10, 0, false) == Resync::AtEnd);
  CHECK(aok::resyncPlan(12, 10, 100, false) == Resync::AtEnd);
  CHECK(aok::resyncPlan(10, 10, 40, false) == Resync::None);
  CHECK(aok::resyncPlan(10, 10, 40, true) == Resync::ViaEnd);
  CHECK(aok::resyncPlan(1, 1, 99, true) == Resync::ViaEnd);
  // the shorter trip: 30 -> 0 -> 40 is 70; 30 -> 100 -> 40 is 130
  CHECK(aok::resyncEnd(30, 40) == 0);
  CHECK(aok::resyncEnd(70, 60) == 100);
  CHECK(aok::resyncEnd(50, 50) == 0);
  // counting
  uint8_t n = 0;
  for (int k = 0; k < 10; ++k) n = aok::afterRun(n, false);
  CHECK(n == 10);
  CHECK(aok::afterRun(n, true) == 0);
  CHECK(aok::afterRun(255, false) == 255);
  // the whole loop: ten part-way moves, then a middle target goes via the nearer end, then counting starts again
  n = 0;
  for (int k = 0; k < 10; ++k) { CHECK(aok::resyncPlan(n, 10, 30, true) == Resync::None); n = aok::afterRun(n, false); }
  CHECK(aok::resyncPlan(n, 10, 30, true) == Resync::ViaEnd);
  n = aok::afterRun(n, true);   // the run to the end stop
  n = aok::afterRun(n, false);  // then on to 30
  CHECK(n == 1 && aok::resyncPlan(n, 10, 30, true) == Resync::None);

  std::string out;
  CHECK(aok::parseHostList("", out) == 0 && out.empty());
  CHECK(aok::parseHostList("AOK-Blinds.lan, blinds.home.arpa.", out) == 2 && out == "aok-blinds.lan,blinds.home.arpa");
  CHECK(aok::parseHostList("a.lan b.lan,a.lan", out) == 2 && out == "a.lan,b.lan");
  CHECK(aok::parseHostList("a,b,c,d", out) == 4);
  CHECK(aok::parseHostList("a,b,c,d,e", out) == -1);
  CHECK(aok::parseHostList("-bad.lan", out) == -1);
  CHECK(aok::parseHostList("bad-.lan", out) == -1);
  CHECK(aok::parseHostList("a..lan", out) == -1);
  CHECK(aok::parseHostList("evil.com/x", out) == -1);
  CHECK(aok::parseHostList("under_score.lan", out) == -1);
  CHECK(aok::parseHostList(std::string(64, 'a') + ".lan", out) == -1);
  CHECK(aok::parseHostList(std::string(63, 'a') + ".lan", out) == 1);
  CHECK(aok::hostInList("aok-blinds.lan", "aok-blinds.lan,blinds.home.arpa"));
  CHECK(aok::hostInList("blinds.home.arpa", "aok-blinds.lan,blinds.home.arpa"));
  CHECK(!aok::hostInList("blinds.lan", "aok-blinds.lan"));
  CHECK(!aok::hostInList("", "aok-blinds.lan"));
  CHECK(!aok::hostInList("a.lan", ""));
  // setup Wi-Fi: first-time setup works, a saved network needs the admin there
  CHECK(aok::setupWifiMayChange(true, false, false));
  CHECK(!aok::setupWifiMayChange(true, true, false));
  CHECK(aok::setupWifiMayChange(true, true, true));
  CHECK(aok::setupWifiMayChange(false, true, false));

  // OTA variant: each build asks the manifest for its own file, and release.yml writes that key
  CHECK(aok::otaKey("") == "ota" && aok::otaKey("s3") == "ota_s3" && aok::otaKey("eth") == "ota_eth");
#if defined(USE_ETH)
  CHECK(aok::otaKey() == "ota_eth");
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
  CHECK(aok::otaKey() == "ota_s3");
#else
  CHECK(aok::otaKey() == "ota");
#endif
  std::ifstream yml(".github/workflows/release.yml");
  std::stringstream rel;
  rel << yml.rdbuf();
  CHECK(yml.good());
  for (const char* v : {"", "s3", "eth"}) {
    const std::string line = "\"" + aok::otaKey(v) + "\": \"" + aok::otaAsset(v) + "\"";
    CHECK(rel.str().find(line) != std::string::npos);
    CHECK(rel.str().find("cp site/firmware/aok-blind-bridge-$v" + aok::otaAsset(v).substr(16) + " site/firmware/" + aok::otaAsset(v)) != std::string::npos);
  }
  // own remote ID: fixed offset from the hand remote's, never 0, the hand remote's or a followed one
  auto none = [](uint8_t) { return false; };
  CHECK(aok::pickOwnId(0x3F, none) == 0x99);
  CHECK(aok::pickOwnId(0x3F, none) == aok::pickOwnId(0x3F, none));  // same remote, same ID after a re-pair
  CHECK(aok::pickOwnId(0xA6, none) == 0x01);                         // wraps past 0
  CHECK(aok::pickOwnId(0x3F, [](uint8_t id) { return id == 0x99 || id == 0x9A; }) == 0x9B);
  // the own prefix and codes are only taken while no motor uses them
  CHECK(aok::takeNewOwnIdentity(0) && !aok::takeNewOwnIdentity(1u << 2));
  // held blinds: a lock and wind stop every move, an open window only closing
  CHECK(aok::isHeld(true, false, false, false) && aok::isHeld(false, true, false, false));
  CHECK(!aok::isHeld(false, true, false, true) && !aok::isHeld(true, true, true, true) && aok::isHeld(false, true, false, true, true));
  CHECK(aok::isHeld(false, false, true, true) && !aok::isHeld(false, false, true, false) && !aok::isHeld(false, false, false, true));
  CHECK(aok::heldPart(0b0111, 0b0010) == 0b0010);  // a held member of a group
  CHECK(aok::heldPart(0b0111, 0b0111) == 0b0111);  // the same channels
  CHECK(aok::heldPart(0b0011, 0b0110) == 0b0010);  // overlapping groups
  CHECK(aok::heldPart(0b0010, 0b0111) == 0);       // one blind of a held group still moves
  CHECK(aok::heldPart(0b0001, 0b0110) == 0);
  // firmware images: this chip, this project, this board (test_bridge.cpp tries whole uploads)
  CHECK(std::string(aok::kBuildMark) == std::string(aok::kBuildMark, aok::kBuildMarkName) + aok::otaKey() + ";");
  const auto check = [](const std::string& marks, char chip) {
    std::string f(64, '\0');
    f[0] = '\xE9'; f[12] = chip; f.replace(32, 4, "\x32\x54\xCD\xAB"); f += marks;
    aok::ImageCheck c;
    for (char b : f) { const uint8_t u = static_cast<uint8_t>(b); c.feed(&u, 1); }
    return c.problem(true) == nullptr;
  };
  CHECK(check(aok::kBuildMark, aok::kChipId) && !check(aok::kBuildMark, aok::kChipId ? 0 : 9));
  CHECK(!check("aok-blind-bridge build:ota_x;", aok::kChipId) && !check("aok-blind-bridge build:", aok::kChipId));
  // requests: a normal one is let through whole, a form stops before its "/", time runs out
  const auto pass = [](const std::string& text) { aok::RequestGuard g(0); size_t n = 0; while (n < text.size() && g.take(text[n], 1)) ++n; return n; };
  const std::string post = "POST / HTTP/1.1\r\nContent-Type: application/json\r\n\r\n{\"name\":\"multipart/x & y\"}";
  CHECK(pass(post) == post.size());
  CHECK(pass("POST / HTTP/1.1\r\nContent-Type: multipart/form-data") == 40);
  aok::RequestGuard slow(1000);
  CHECK(slow.take('G', 5999) && !slow.take('E', 6001) && slow.code() == 408);
  aok::RequestGuard up(0);
  up.allowUpload(3, 0);
  CHECK(up.take('a', 9000) && up.take('b', 18000) && up.take('c', 18001) && !up.take('d', 18002) && !up.refused());
  // pins: each build's own wiring (platformio.ini) passes; flash, input-only, missing and double-used ones don't
  const auto wiring = [](int sck, int miso, int mosi, int cs, int gdo0, int gdo2, int led) {
    const aok::PinUse p[] = {{"SCK", sck, true}, {"MISO", miso, false}, {"MOSI", mosi, true}, {"CSN", cs, true}, {"GDO0", gdo0, true}, {"GDO2", gdo2, false}, {"LED", led, true}};
    return aok::pinsProblem(p, 7);
  };
#if defined(USE_ETH)
  CHECK(wiring(14, 35, 15, 4, 32, 33, -1).empty());
  CHECK(!wiring(14, 35, 15, 4, 23, 33, -1).empty());  // the Ethernet chip's
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
  CHECK(wiring(12, 13, 11, 10, 14, 9, -1).empty());
  CHECK(!wiring(12, 13, 11, 10, 30, 9, -1).empty());
  CHECK(!wiring(18, 19, 23, 5, 12, 27, 2).empty());  // a backup from the other board
#else
  CHECK(wiring(18, 19, 23, 5, 12, 27, 2).empty());
  CHECK(!wiring(18, 19, 23, 5, 34, 27, 2).empty() && wiring(18, 19, 23, 5, 12, 34, 2).empty());
#endif
  CHECK(!wiring(-1, 13, 11, 10, 14, 9, -1).empty() && !wiring(12, 12, 15, 4, 14, 33, -1).empty() && !wiring(1000, 13, 15, 4, 14, 33, -1).empty());
  CHECK(aok::mhzValid(433.92f) && aok::mhzValid(868.3f) && !aok::mhzValid(0) && !aok::mhzValid(500));
  if (failures) return 1;
  std::printf("drift, host names, OTA variants, own ID, holds, images, requests and pins ok\n");
  return 0;
}
