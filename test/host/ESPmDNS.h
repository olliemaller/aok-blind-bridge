#pragma once
#include "Arduino.h"
struct FakeMdns {
  bool begin(const char*) { return true; } void addService(const char*, const char*, int) {}
  int queryService(const char*, const char*) { return 0; }
  String hostname(int) { return ""; } IPAddress IP(int) { return IPAddress(); } uint16_t port(int) { return 0; }
  IPAddress queryHost(const char*, int) { return IPAddress(); }
};
inline FakeMdns MDNS;
