// A socket the tests feed: bytes arrive at the times they were queued for.
#pragma once
#include "Arduino.h"
#include "Client.h"

struct FakeSocket {
  std::vector<std::pair<uint64_t, char>> in;  // arrival time (us) and byte, in order
  size_t pos = 0;
  std::string out;
  bool open = true;
  size_t ready() const {
    return std::upper_bound(in.begin() + pos, in.end(), fake::us, [](uint64_t t, const std::pair<uint64_t, char>& b) { return t < b.first; }) - (in.begin() + pos);
  }
};

class WiFiClient : public Client {
 public:
  WiFiClient() {}
  explicit WiFiClient(std::shared_ptr<FakeSocket> s) : s_(s) {}
  int connect(IPAddress, uint16_t) override { return 0; }
  int connect(const char*, uint16_t) override { return 0; }
  int connect(IPAddress, uint16_t, int32_t) { return 0; }
  size_t write(uint8_t b) override { return write(&b, 1); }
  size_t write(const uint8_t* b, size_t n) override { if (s_) s_->out.append(reinterpret_cast<const char*>(b), n); return n; }
  size_t write_P(PGM_P b, size_t n) { return write(reinterpret_cast<const uint8_t*>(b), n); }
  size_t write(const char* b, size_t n) { return write(reinterpret_cast<const uint8_t*>(b), n); }
  size_t write(Stream&) { return 0; }
  int available() override { return s_ ? static_cast<int>(s_->ready()) : 0; }
  int read() override { uint8_t b; return read(&b, 1) == 1 ? b : -1; }
  int read(uint8_t* b, size_t n) override {
    if (!s_ || !s_->ready()) { fake::us += 100; return -1; }
    n = std::min(n, s_->ready());
    for (size_t k = 0; k < n; ++k) b[k] = static_cast<uint8_t>(s_->in[s_->pos++].second);
    return static_cast<int>(n);
  }
  int peek() override { return -1; }
  void flush() override {}
  void stop() override { if (s_) s_->open = false; s_.reset(); }
  uint8_t connected() override { return s_ && (s_->open || s_->ready()); }
  operator bool() override { return connected(); }
  int setTimeout(uint32_t) { return 0; }
  IPAddress remoteIP() const { return IPAddress(192, 0, 2, 50); }
  IPAddress localIP() const { return IPAddress(192, 0, 2, 10); }

 private:
  std::shared_ptr<FakeSocket> s_;
};

class WiFiServer {
 public:
  WiFiServer(int) {}
  WiFiServer(IPAddress, int) {}
  void begin(int = 0) {}
  void close() {}
  void setNoDelay(bool) {}
  WiFiClient available() { if (!next) return WiFiClient(); WiFiClient c(next); next.reset(); return c; }
  static inline std::shared_ptr<FakeSocket> next;
};
