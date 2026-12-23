#pragma once
#include "WiFiClient.h"
enum { WL_CONNECTED = 3, WL_DISCONNECTED = 6 };
enum { WIFI_STA = 1, WIFI_AP = 2, WIFI_AP_STA = 3, WIFI_AUTH_OPEN = 0, WIFI_SCAN_RUNNING = -1 };
typedef int WiFiEvent_t;
enum { ARDUINO_EVENT_ETH_START, ARDUINO_EVENT_ETH_GOT_IP, ARDUINO_EVENT_ETH_DISCONNECTED, ARDUINO_EVENT_ETH_STOP };
struct FakeWiFi {
  int st = WL_CONNECTED;
  int status() { return st; }
  IPAddress localIP() { return IPAddress(192, 0, 2, 10); }
  IPAddress softAPIP() { return IPAddress(192, 168, 4, 1); }
  int RSSI(int = 0) { return -50; }
  String SSID(int) { return "Home"; }
  int encryptionType(int) { return 1; }
  void macAddress(uint8_t* m) { for (int k = 0; k < 6; ++k) m[k] = static_cast<uint8_t>(k); }
  int getMode() { return WIFI_STA; }
  void mode(int) {} void setSleep(bool) {} void persistent(bool) {} void setAutoReconnect(bool) {}
  void setHostname(const char*) {} void disconnect() {} void begin(const char*, const char*) {}
  void softAP(const char*) {} void softAPdisconnect(bool) {}
  template <class F> void onEvent(F) {}
  int scanComplete() { return 0; } int scanNetworks(bool, bool) { return 0; } void scanDelete() {}
};
inline FakeWiFi WiFi;
