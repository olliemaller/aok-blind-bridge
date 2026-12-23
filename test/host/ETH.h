#pragma once
#include "WiFi.h"
#define ETH_PHY_ADDR 1
#define ETH_PHY_POWER 16
#define ETH_PHY_MDC 23
#define ETH_PHY_MDIO 18
#define ETH_PHY_TYPE ETH_PHY_LAN8720
#define ETH_CLK_MODE ETH_CLOCK_GPIO0_IN
enum { ETH_PHY_LAN8720, ETH_CLOCK_GPIO0_IN };
struct FakeEth {
  IPAddress localIP() { return IPAddress(192, 0, 2, 11); }
  void setHostname(const char*) {}
  void begin(int, int, int, int, int, int) {}
};
inline FakeEth ETH;
