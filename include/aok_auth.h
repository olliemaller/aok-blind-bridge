// Web page login: SHA-256, HMAC-SHA256 and PBKDF2-HMAC-SHA256, plus the session,
// challenge and lockout bookkeeping. Header-only and free of Arduino so the host
// tests can check it against published test vectors.
//
// How the login works (the password never crosses the network):
//   key   = PBKDF2-HMAC-SHA256(password, salt, kAuthIterations), worked out in the browser
//   proof = HMAC-SHA256(key, nonce), where the nonce is a one-time challenge from the bridge
// The bridge stores only salt and key. A changed password's new key travels wrapped:
//   wrapped = newKey XOR HMAC-SHA256(oldKey, "rekey:" + nonce)
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace aok {

constexpr uint32_t kAuthIterations = 10000;
constexpr size_t kAuthSaltBytes = 16, kAuthKeyBytes = 32, kAuthNonceBytes = 16;

// ---------------------------------------------------------------- SHA-256 (FIPS 180-4)
class Sha256 {
 public:
  Sha256() { reset(); }
  void reset() {
    static const uint32_t kInit[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                      0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::memcpy(h_, kInit, sizeof(h_));
    len_ = 0;
    fill_ = 0;
  }
  void update(const void* data, size_t n) {
    const uint8_t* p = static_cast<const uint8_t*>(data);
    len_ += n;
    while (n) {
      const size_t take = (64 - fill_) < n ? (64 - fill_) : n;
      std::memcpy(buf_ + fill_, p, take);
      fill_ += take; p += take; n -= take;
      if (fill_ == 64) { block(buf_); fill_ = 0; }
    }
  }
  void final(uint8_t out[32]) {
    const uint64_t bits = len_ * 8;
    const uint8_t pad = 0x80, zero = 0;
    update(&pad, 1);
    while (fill_ != 56) update(&zero, 1);
    uint8_t lenBytes[8];
    for (int k = 0; k < 8; ++k) lenBytes[k] = static_cast<uint8_t>(bits >> (56 - 8 * k));
    update(lenBytes, 8);
    for (int k = 0; k < 8; ++k)
      for (int b = 0; b < 4; ++b) out[4 * k + b] = static_cast<uint8_t>(h_[k] >> (24 - 8 * b));
  }

 private:
  static uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
  void block(const uint8_t* p) {
    static const uint32_t K[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t w[64];
    for (int k = 0; k < 16; ++k)
      w[k] = (uint32_t(p[4 * k]) << 24) | (uint32_t(p[4 * k + 1]) << 16) | (uint32_t(p[4 * k + 2]) << 8) | p[4 * k + 3];
    for (int k = 16; k < 64; ++k) {
      const uint32_t s0 = rotr(w[k - 15], 7) ^ rotr(w[k - 15], 18) ^ (w[k - 15] >> 3);
      const uint32_t s1 = rotr(w[k - 2], 17) ^ rotr(w[k - 2], 19) ^ (w[k - 2] >> 10);
      w[k] = w[k - 16] + s0 + w[k - 7] + s1;
    }
    uint32_t a = h_[0], b = h_[1], c = h_[2], d = h_[3], e = h_[4], f = h_[5], g = h_[6], h = h_[7];
    for (int k = 0; k < 64; ++k) {
      const uint32_t t1 = h + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + K[k] + w[k];
      const uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
      h = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    h_[0] += a; h_[1] += b; h_[2] += c; h_[3] += d; h_[4] += e; h_[5] += f; h_[6] += g; h_[7] += h;
  }
  uint32_t h_[8];
  uint64_t len_;
  uint8_t buf_[64];
  size_t fill_;
};

inline void sha256(const void* data, size_t n, uint8_t out[32]) {
  Sha256 s; s.update(data, n); s.final(out);
}

// ---------------------------------------------------------------- HMAC-SHA256 (RFC 2104)
// Keeps the inner and outer states after the key, so PBKDF2 doesn't hash the key every round.
class HmacSha256 {
 public:
  HmacSha256(const void* key, size_t keyLen) {
    uint8_t k[64] = {0};
    if (keyLen > 64) sha256(key, keyLen, k);
    else if (keyLen) std::memcpy(k, key, keyLen);
    uint8_t ipad[64], opad[64];
    for (int i = 0; i < 64; ++i) { ipad[i] = k[i] ^ 0x36; opad[i] = k[i] ^ 0x5c; }
    inner_.update(ipad, 64);
    outer_.update(opad, 64);
  }
  void mac(const void* msg, size_t n, uint8_t out[32]) const {
    Sha256 in = inner_, outer = outer_;
    uint8_t h[32];
    in.update(msg, n); in.final(h);
    outer.update(h, 32); outer.final(out);
  }

 private:
  Sha256 inner_, outer_;
};

inline void hmacSha256(const void* key, size_t keyLen, const void* msg, size_t n, uint8_t out[32]) {
  HmacSha256(key, keyLen).mac(msg, n, out);
}

// ---------------------------------------------------------------- PBKDF2-HMAC-SHA256 (RFC 8018), 32-byte output
inline void pbkdf2Sha256(const void* pass, size_t passLen, const uint8_t* salt, size_t saltLen,
                         uint32_t iterations, uint8_t out[32]) {
  const HmacSha256 prf(pass, passLen);
  uint8_t first[64 + 4];
  const size_t n = saltLen > 64 ? 64 : saltLen;
  std::memcpy(first, salt, n);
  first[n] = 0; first[n + 1] = 0; first[n + 2] = 0; first[n + 3] = 1;  // block index 1
  uint8_t u[32];
  prf.mac(first, n + 4, u);
  std::memcpy(out, u, 32);
  for (uint32_t i = 1; i < iterations; ++i) {
    prf.mac(u, 32, u);
    for (int b = 0; b < 32; ++b) out[b] ^= u[b];
  }
}

// ---------------------------------------------------------------- hex and comparisons
inline std::string toHex(const uint8_t* p, size_t n) {
  static const char* d = "0123456789abcdef";
  std::string s(n * 2, '0');
  for (size_t k = 0; k < n; ++k) { s[2 * k] = d[p[k] >> 4]; s[2 * k + 1] = d[p[k] & 15]; }
  return s;
}

// Exactly `bytes` bytes as lower- or upper-case hex; anything else is refused.
inline bool fromHex(const std::string& s, uint8_t* out, size_t bytes) {
  if (s.size() != bytes * 2) return false;
  for (size_t k = 0; k < s.size(); ++k) {
    const char c = s[k];
    int v;
    if (c >= '0' && c <= '9') v = c - '0';
    else if (c >= 'a' && c <= 'f') v = c - 'a' + 10;
    else if (c >= 'A' && c <= 'F') v = c - 'A' + 10;
    else return false;
    if (k % 2 == 0) out[k / 2] = static_cast<uint8_t>(v << 4);
    else out[k / 2] |= static_cast<uint8_t>(v);
  }
  return true;
}

// Compares without stopping at the first difference, so timing doesn't leak how much matched.
inline bool sameBytes(const uint8_t* a, const uint8_t* b, size_t n) {
  uint8_t diff = 0;
  for (size_t k = 0; k < n; ++k) diff |= a[k] ^ b[k];
  return diff == 0;
}

inline bool sameText(const std::string& a, const std::string& b) {
  if (a.size() != b.size()) return false;
  return sameBytes(reinterpret_cast<const uint8_t*>(a.data()), reinterpret_cast<const uint8_t*>(b.data()), a.size());
}

// The proof the browser sends for a challenge: HMAC-SHA256(key, nonce text).
inline std::string loginProof(const uint8_t key[32], const std::string& nonceHex) {
  uint8_t m[32];
  hmacSha256(key, 32, nonceHex.data(), nonceHex.size(), m);
  return toHex(m, 32);
}

// Unwraps a new key sent with a password change: wrapped XOR HMAC(oldKey, "rekey:" + nonce).
inline void unwrapKey(const uint8_t oldKey[32], const std::string& nonceHex, const uint8_t wrapped[32], uint8_t out[32]) {
  const std::string msg = "rekey:" + nonceHex;
  uint8_t pad[32];
  hmacSha256(oldKey, 32, msg.data(), msg.size(), pad);
  for (int k = 0; k < 32; ++k) out[k] = wrapped[k] ^ pad[k];
}

// The value of one cookie in a Cookie header ("a=1; b=2"), or "" when it's not there.
inline std::string cookieValue(const std::string& header, const std::string& name) {
  size_t k = 0;
  while (k < header.size()) {
    while (k < header.size() && (header[k] == ' ' || header[k] == ';')) ++k;
    size_t end = header.find(';', k);
    if (end == std::string::npos) end = header.size();
    const size_t eq = header.find('=', k);
    if (eq != std::string::npos && eq < end && header.compare(k, eq - k, name) == 0 && eq - k == name.size()) {
      size_t vEnd = end;
      while (vEnd > eq + 1 && header[vEnd - 1] == ' ') --vEnd;
      return header.substr(eq + 1, vEnd - eq - 1);
    }
    k = end;
  }
  return "";
}

// Seconds to wait before the next try after `failures` wrong passwords in a row:
// 5 free tries, then 30 s doubling each time, up to 15 minutes.
inline uint32_t loginBackoffSeconds(uint32_t failures) {
  if (failures < 5) return 0;
  const uint32_t step = failures - 5;
  return step >= 5 ? 900 : (30u << step) > 900 ? 900 : (30u << step);
}

// ---------------------------------------------------------------- one-time challenges
// A few at once, so two open pages don't use up each other's. Each lasts 2 minutes and works once.
class NonceBook {
 public:
  static constexpr size_t kSlots = 4;
  static constexpr uint32_t kLifeMs = 120000;
  void issue(const std::string& nonceHex, uint32_t nowMs) {
    // the first free slot, else the oldest challenge
    size_t slot = kSlots;
    for (size_t k = 0; k < kSlots && slot == kSlots; ++k) if (!e_[k].live) slot = k;
    if (slot == kSlots) {
      slot = 0;
      for (size_t k = 1; k < kSlots; ++k)
        if (static_cast<uint32_t>(nowMs - e_[k].issuedMs) > static_cast<uint32_t>(nowMs - e_[slot].issuedMs)) slot = k;
    }
    e_[slot].nonce = nonceHex; e_[slot].issuedMs = nowMs; e_[slot].live = true;
  }
  // True once for a nonce that was issued and hasn't expired; it's gone afterwards either way.
  bool take(const std::string& nonceHex, uint32_t nowMs) {
    for (auto& x : e_) {
      if (!x.live || !sameText(x.nonce, nonceHex)) continue;
      x.live = false;
      return static_cast<uint32_t>(nowMs - x.issuedMs) <= kLifeMs;
    }
    return false;
  }
  void clear() { for (auto& x : e_) x.live = false; }

 private:
  struct Entry { std::string nonce; uint32_t issuedMs = 0; bool live = false; };
  Entry e_[kSlots];
};

// ---------------------------------------------------------------- signed-in browsers
// Stores SHA-256 of each session token, never the token itself. A session that isn't
// remembered ends after 12 hours without use; a remembered one after 30 days, counted on
// the wall clock when the bridge has the time, else on its own clock.
class SessionBook {
 public:
  static constexpr size_t kSlots = 6;
  static constexpr uint32_t kIdleMs = 12u * 3600u * 1000u;
  static constexpr uint32_t kRememberMs = 30u * 24u * 3600u * 1000u;
  static constexpr uint32_t kRememberS = 30u * 24u * 3600u;

  // Adds a session; the least recently used one makes room when all slots are full.
  void add(const std::string& tokenHash, bool remember, uint32_t nowMs, uint32_t nowEpoch) {
    size_t slot = 0;
    bool found = false;
    for (size_t k = 0; k < kSlots && !found; ++k) if (!e_[k].live) { slot = k; found = true; }
    if (!found)
      for (size_t k = 1; k < kSlots; ++k)
        if (static_cast<uint32_t>(nowMs - e_[k].lastMs) > static_cast<uint32_t>(nowMs - e_[slot].lastMs)) slot = k;
    Entry& x = e_[slot];
    x.hash = tokenHash; x.live = true; x.remember = remember; x.lastMs = nowMs; x.startMs = nowMs;
    x.expiresEpoch = remember && nowEpoch ? nowEpoch + kRememberS : 0;
  }
  // True when the token's session is live; refreshes its idle timer.
  bool check(const std::string& tokenHash, uint32_t nowMs, uint32_t nowEpoch) {
    for (auto& x : e_) {
      if (!x.live || !sameText(x.hash, tokenHash)) continue;
      if (expired(x, nowMs, nowEpoch)) { x.live = false; return false; }
      x.lastMs = nowMs;
      return true;
    }
    return false;
  }
  bool remove(const std::string& tokenHash) {
    for (auto& x : e_) if (x.live && sameText(x.hash, tokenHash)) { x.live = false; return true; }
    return false;
  }
  void clear() { for (auto& x : e_) x.live = false; }

  // Remembered sessions with a wall-clock end, as "hash:epoch,hash:epoch", to keep across restarts.
  std::string saved() const {
    std::string s;
    for (const auto& x : e_) {
      if (!x.live || !x.remember || !x.expiresEpoch) continue;
      if (!s.empty()) s += ',';
      s += x.hash + ':' + std::to_string(x.expiresEpoch);
    }
    return s;
  }
  // Loads what saved() wrote, after a restart. Malformed entries are skipped.
  void load(const std::string& s, uint32_t nowMs) {
    clear();
    size_t k = 0, slot = 0;
    while (k < s.size() && slot < kSlots) {
      size_t end = s.find(',', k);
      if (end == std::string::npos) end = s.size();
      const std::string item = s.substr(k, end - k);
      const size_t colon = item.find(':');
      k = end + 1;
      if (colon != 64) continue;
      const std::string hash = item.substr(0, 64), num = item.substr(65);
      uint8_t probe[32];
      if (!fromHex(hash, probe, 32) || num.empty() || num.size() > 10 || num.find_first_not_of("0123456789") != std::string::npos) continue;
      const unsigned long long epoch = std::stoull(num);
      if (epoch > 0xFFFFFFFFull) continue;
      Entry& x = e_[slot++];
      x.hash = hash; x.live = true; x.remember = true; x.lastMs = nowMs; x.startMs = nowMs;
      x.expiresEpoch = static_cast<uint32_t>(epoch);
    }
  }

 private:
  struct Entry {
    std::string hash;
    uint32_t lastMs = 0, startMs = 0, expiresEpoch = 0;
    bool live = false, remember = false;
  };
  static bool expired(const Entry& x, uint32_t nowMs, uint32_t nowEpoch) {
    if (!x.remember) return static_cast<uint32_t>(nowMs - x.lastMs) > kIdleMs;
    if (x.expiresEpoch && nowEpoch) return nowEpoch >= x.expiresEpoch;
    return static_cast<uint32_t>(nowMs - x.startMs) > kRememberMs;  // no time yet: at most 30 days of uptime
  }
  Entry e_[kSlots];
};

}  // namespace aok
