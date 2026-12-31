#pragma once
#include "WiFiClient.h"
struct PubSubClient {
  static inline std::string lastHost, lastUser, lastPass;  // the last login tried
  static inline int tries = 0;
  bool up = false;
  std::string host;
  std::function<void(char*, uint8_t*, unsigned)> cb;
  explicit PubSubClient(WiFiClient&) {}
  void setServer(const char* h, uint16_t) { host = h; }
  void setSocketTimeout(int) {}
  void setBufferSize(int) {}
  void setCallback(std::function<void(char*, uint8_t*, unsigned)> f) { cb = f; }
  bool login(const char* u, const char* p) { lastHost = host; lastUser = u; lastPass = p; ++tries; return up = true; }
  bool connect(const char*) { return login("", ""); }
  bool connect(const char*, const char* u, const char* p) { return login(u, p); }
  bool connect(const char*, const char*, int, bool, const char*) { return login("", ""); }
  bool connect(const char*, const char* u, const char* p, const char*, int, bool, const char*) { return login(u, p); }
  bool connected() { return up; }
  void disconnect() { up = false; }
  int state() { return up ? 0 : -1; }
  void loop() {}
  bool subscribe(const char*) { return true; }
  bool publish(const char*, const char*, bool = false) { return true; }
};
