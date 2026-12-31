#pragma once
#include "Arduino.h"
enum WStype_t { WStype_CONNECTED };
struct WebSocketsServer {
  static inline int clients = 0;
  static inline std::string last;
  explicit WebSocketsServer(int) {}
  template <class F> void onValidateHttpHeader(F, const char**, int) {}
  void begin() {} void loop() {} void disconnect() {} void disconnect(uint8_t) {}
  template <class F> void onEvent(F) {}
  int connectedClients() { return clients; }
  void broadcastTXT(String& s) { last = s.c_str(); }
};
