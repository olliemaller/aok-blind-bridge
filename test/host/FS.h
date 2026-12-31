#pragma once
#include "Arduino.h"
namespace fs {
struct File : Stream {
  operator bool() { return false; } bool isDirectory() { return false; } String name() { return ""; } size_t size() { return 0; }
  int available() override { return 0; } int read() override { return -1; } int peek() override { return -1; }
  void flush() override {} size_t write(uint8_t) override { return 0; } void close() {}
};
struct FS { File open(const String&, const char* = "r") { return File(); } bool exists(const String&) { return false; } };
}
using fs::File; using fs::FS;
