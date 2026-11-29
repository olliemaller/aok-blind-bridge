// Host test for the web page login: g++ -std=c++17 -I include test/test_auth.cpp
// Vectors: FIPS 180-2 (SHA-256), RFC 4231 (HMAC-SHA256), RFC 7914 section 11 (PBKDF2-HMAC-SHA256),
// and the login values from Python's hashlib, which the page's JavaScript is checked against too.
#include <cstdio>
#include <string>

#include "aok_auth.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

static std::string shaHex(const std::string& s) {
  uint8_t h[32];
  aok::sha256(s.data(), s.size(), h);
  return aok::toHex(h, 32);
}

static std::string hmacHex(const std::string& key, const std::string& msg) {
  uint8_t h[32];
  aok::hmacSha256(key.data(), key.size(), msg.data(), msg.size(), h);
  return aok::toHex(h, 32);
}

static std::string pbkdf2Hex(const std::string& pass, const std::string& salt, uint32_t c) {
  uint8_t h[32];
  aok::pbkdf2Sha256(pass.data(), pass.size(), reinterpret_cast<const uint8_t*>(salt.data()), salt.size(), c, h);
  return aok::toHex(h, 32);
}

int main() {
  // SHA-256: empty, "abc", the two-block message, and a long one fed in odd-sized pieces
  CHECK(shaHex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  CHECK(shaHex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  CHECK(shaHex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
        "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
  {
    aok::Sha256 s;
    const std::string a(1000, 'a');
    for (size_t k = 0; k < a.size(); k += 7) s.update(a.data() + k, a.size() - k < 7 ? a.size() - k : 7);
    uint8_t h[32];
    s.final(h);
    CHECK(aok::toHex(h, 32) == "41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3");
  }

  // HMAC-SHA256, RFC 4231 cases 1, 2 and 6 (key longer than a block)
  CHECK(hmacHex(std::string(20, '\x0b'), "Hi There") == "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7");
  CHECK(hmacHex("Jefe", "what do ya want for nothing?") == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
  CHECK(hmacHex(std::string(131, '\xaa'), "Test Using Larger Than Block-Size Key - Hash Key First") ==
        "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54");

  // PBKDF2-HMAC-SHA256, RFC 7914 (first 32 bytes)
  CHECK(pbkdf2Hex("passwd", "salt", 1) == "55ac046e56e3089fec1691c22544b605f94185216dde0465e68b9d57c20dacbc");
  CHECK(pbkdf2Hex("Password", "NaCl", 80000) == "4ddcd8f60b98be21830cee5ef22701f9641a4418d04c0414aeff08876b34ab56");

  // the login itself, with the bridge's iteration count
  uint8_t salt[16], key[32], newSalt[16];
  CHECK(aok::fromHex("00112233445566778899aabbccddeeff", salt, 16));
  CHECK(aok::fromHex("ffeeddccbbaa99887766554433221100", newSalt, 16));
  aok::pbkdf2Sha256("hunter2-blinds", 14, salt, 16, aok::kAuthIterations, key);
  CHECK(aok::toHex(key, 32) == "bb0524cae5c65634a7d50f232bfaac56366de5d402bcde9fbd12e8729360efeb");
  const std::string nonce = "0f1e2d3c4b5a69788796a5b4c3d2e1f0";
  CHECK(aok::loginProof(key, nonce) == "2c4ba8fec605dabe6f7ebc3afeb15c12008f08556b83e33583c92c33bae53a83");
  {
    uint8_t wrapped[32], unwrapped[32];
    CHECK(aok::fromHex("d107b8234093c6689d95f7f0f6993a152ec790acfb9f6316dd1b38d8e1cfee62", wrapped, 32));
    aok::unwrapKey(key, nonce, wrapped, unwrapped);
    CHECK(aok::toHex(unwrapped, 32) == "15b143a8cd4e638d431ef5ef336fcb51075db2a4ae3946c5f3d032bffde1351c");
    uint8_t direct[32];
    aok::pbkdf2Sha256("new-pass", 8, newSalt, 16, aok::kAuthIterations, direct);
    CHECK(aok::sameBytes(direct, unwrapped, 32));
  }

  // hex: exact length and digits only
  {
    uint8_t b[2];
    CHECK(aok::fromHex("aBcD", b, 2) && b[0] == 0xab && b[1] == 0xcd);
    CHECK(!aok::fromHex("abc", b, 2));
    CHECK(!aok::fromHex("abcde", b, 2));
    CHECK(!aok::fromHex("abcg", b, 2));
    CHECK(!aok::fromHex("", b, 2));
  }
  CHECK(aok::sameText("abc", "abc"));
  CHECK(!aok::sameText("abc", "abd"));
  CHECK(!aok::sameText("abc", "ab"));

  // cookies
  CHECK(aok::cookieValue("bbs=abc", "bbs") == "abc");
  CHECK(aok::cookieValue("x=1; bbs=abc; y=2", "bbs") == "abc");
  CHECK(aok::cookieValue("xbbs=1; bbs=ok", "bbs") == "ok");
  CHECK(aok::cookieValue("bbsx=1", "bbs") == "");
  CHECK(aok::cookieValue("", "bbs") == "");
  CHECK(aok::cookieValue("bbs=", "bbs") == "");
  CHECK(aok::cookieValue("a=1;bbs=v2 ", "bbs") == "v2");

  // lockout: 5 free tries, then 30 s doubling, capped at 15 minutes
  CHECK(aok::loginBackoffSeconds(0) == 0);
  CHECK(aok::loginBackoffSeconds(4) == 0);
  CHECK(aok::loginBackoffSeconds(5) == 30);
  CHECK(aok::loginBackoffSeconds(6) == 60);
  CHECK(aok::loginBackoffSeconds(9) == 480);
  CHECK(aok::loginBackoffSeconds(10) == 900);
  CHECK(aok::loginBackoffSeconds(4000000000u) == 900);

  // challenges: single use, expire, four at once, oldest makes room
  {
    aok::NonceBook nb;
    nb.issue("n1", 1000);
    CHECK(!nb.take("n2", 1000));
    CHECK(nb.take("n1", 2000));
    CHECK(!nb.take("n1", 2000));
    nb.issue("n3", 0xFFFFF000u);  // across the millis() wrap
    CHECK(nb.take("n3", 0x00001000u));
    nb.issue("old", 0);
    CHECK(!nb.take("old", aok::NonceBook::kLifeMs + 1));
    for (int k = 0; k < 4; ++k) nb.issue("a" + std::to_string(k), 100 + k);
    nb.issue("a4", 200);  // replaces a0
    CHECK(!nb.take("a0", 300));
    CHECK(nb.take("a1", 300) && nb.take("a2", 300) && nb.take("a3", 300) && nb.take("a4", 300));
    nb.issue("c", 0);
    nb.clear();
    CHECK(!nb.take("c", 0));
    CHECK(!nb.take("", 0));
  }

  // sessions
  {
    using SB = aok::SessionBook;
    const std::string h1(64, '1'), h2(64, '2'), h3(64, '3');
    SB sb;
    sb.add(h1, false, 0, 0);
    CHECK(sb.check(h1, SB::kIdleMs, 0));           // used just in time: timer refreshed
    CHECK(sb.check(h1, 2 * SB::kIdleMs, 0));
    CHECK(!sb.check(h1, 3 * SB::kIdleMs + 1, 0));  // idle too long, now gone
    CHECK(!sb.check(h1, 3 * SB::kIdleMs + 1, 0));
    CHECK(!sb.check(h2, 0, 0));
    // remembered, with the time: ends on the wall clock, kept across a restart
    sb.add(h2, true, 0, 1000000);
    CHECK(sb.check(h2, 5 * SB::kIdleMs, 1000000 + SB::kRememberS - 1));
    CHECK(sb.saved() == h2 + ":" + std::to_string(1000000 + SB::kRememberS));
    SB after;
    after.load(sb.saved(), 0);
    CHECK(after.check(h2, 0, 0));  // no time yet after the restart: still valid
    CHECK(after.check(h2, 0, 1000000 + SB::kRememberS - 1));
    CHECK(!after.check(h2, 0, 1000000 + SB::kRememberS));
    // remembered without the time: ends after 30 days of uptime, not saved
    SB nt;
    nt.add(h3, true, 0, 0);
    CHECK(nt.saved().empty());
    CHECK(nt.check(h3, SB::kRememberMs, 0));
    CHECK(!nt.check(h3, SB::kRememberMs + 1, 0));
    // signing out, and clearing everything (password change)
    sb.add(h1, false, 10, 0);
    CHECK(sb.remove(h1));
    CHECK(!sb.remove(h1));
    CHECK(!sb.check(h1, 10, 0));
    sb.clear();
    CHECK(!sb.check(h2, 0, 1000000));
    CHECK(sb.saved().empty());
    // full: the least recently used makes room
    SB full;
    for (int k = 0; k < 6; ++k) full.add(std::string(64, char('a' + k)), false, uint32_t(k), 0);
    CHECK(full.check(std::string(64, 'a'), 10, 0));  // 'a' used last now; 'b' is the oldest
    full.add(std::string(64, 'z'), false, 11, 0);
    CHECK(!full.check(std::string(64, 'b'), 12, 0));
    CHECK(full.check(std::string(64, 'a'), 12, 0) && full.check(std::string(64, 'z'), 12, 0));
    // bad saved text is skipped, not trusted
    SB bad;
    bad.load("zz:1," + std::string(64, 'g') + ":5," + h1 + ":," + h1 + ":99999999999," + h2 + ":12x," + h3 + ":4000000000", 0);
    CHECK(!bad.check(h1, 0, 0) && !bad.check(h2, 0, 0));
    CHECK(bad.check(h3, 0, 3999999999u));
    bad.load("", 0);
    CHECK(!bad.check(h3, 0, 0));
  }

  std::printf(failures ? "%d auth checks FAILED\n" : "auth checks passed\n", failures);
  return failures ? 1 : 0;
}
