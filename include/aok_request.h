// How much of a web request the bridge takes in, and for how long. The framework's web server reads
// everything into memory before any password check, so one request could use it all up or keep the
// bridge waiting. Header-only and free of Arduino so the host tests can check it.
#pragma once

#include <cstddef>
#include <cstdint>

namespace aok {

class RequestGuard {
 public:
  static constexpr size_t kMaxBytes = 24 * 1024;  // a backup of a full bridge is about half of this
  static constexpr uint32_t kMaxMs = 5000;
  static constexpr int kMaxParts = 100;  // each & makes the web server set aside memory for one more argument
  static constexpr uint32_t kUploadStallMs = 10000, kUploadMaxMs = 300000;

  explicit RequestGuard(uint32_t now) : start_(now), last_(now) {}

  // One byte from the browser; false when the request has to stop here (the byte isn't passed on).
  bool take(char c, uint32_t now) {
    if (refused() || !left_) return false;
    if (late(now)) return false;
    last_ = now;
    --left_;
    if (upload_) return true;
    if (!left_) return refuse(413, "that's too large for the bridge");
    if (c == '&' && ++parts_ > kMaxParts) return refuse(413, "too many values in one request");
    return !inHeaders_ || header(c);
  }

  // True once the time is up, or the rest isn't wanted.
  bool late(uint32_t now) {
    if (!refused() && (now - start_ > (upload_ ? kUploadMaxMs : kMaxMs) || (upload_ && now - last_ > kUploadStallMs)))
      refuse(408, "the request took too long");
    return refused();
  }

  // A signed-in firmware upload: this many bytes, and more time.
  void allowUpload(size_t bytes, uint32_t now) { upload_ = true; left_ = bytes; last_ = now; }

  bool refuse(int code, const char* why) { if (!code_) { code_ = code; why_ = why; } return false; }
  bool refused() const { return code_ != 0; }
  size_t left() const { return left_; }
  int code() const { return code_; }
  const char* why() const { return why_; }

 private:
  // The web server's multipart reader waits for ever and trusts the sizes it's given, so a form is
  // cut off before the "/" that makes the server use it. Nothing on the bridge's page sends one.
  bool header(char c) {
    if (skipping_) { if (c == '\n') { skipping_ = false; inHeaders_ = !blank_; } return true; }
    if (c == '\r') { blank_ = !length_; length_ = 0; match_ = 0; skipping_ = true; return true; }
    ++length_;
    static constexpr char kForm[] = "multipart/";
    match_ = c == kForm[match_] ? match_ + 1 : c == 'm';
    return kForm[match_] ? true : refuse(415, "reload the page, then try again");
  }

  uint32_t start_, last_;
  size_t left_ = kMaxBytes, length_ = 0;
  int parts_ = 0, match_ = 0, code_ = 0;
  bool upload_ = false, inHeaders_ = true, skipping_ = false, blank_ = false;
  const char* why_ = "";
};

}  // namespace aok
