#pragma once
#include "Arduino.h"
struct MD5Builder { void begin() {} void add(String) {} void calculate() {} String toString() { return ""; } };
