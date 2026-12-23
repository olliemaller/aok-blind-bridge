// Runs the whole of src/main.cpp on a computer: real web requests go through the framework's own
// WebServer, and what the radio sends is read back from the pin. Needs the libraries PlatformIO
// has installed, so run it after a build: test/run_bridge.sh
#include "../src/main.cpp"

#include "WebSocketsServer.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

// ---- what went out over the air: one entry per command (repeats of a frame are counted once)
struct Sent { uint32_t ms; aok::Action action; uint16_t mask; };
static std::vector<Sent> sent;
static aok::Decoder air;
static void listen() {
  fake::onPulse = [](int pin, int level, uint32_t us) {
    uint64_t p;
    if (pin != pins.gdo0 || !air.feed(us, level, p)) return;
    const aok::Frame f = aok::splitPayload(p);
    if (!sent.empty() && sent.back().action == f.action && sent.back().mask == f.mask && millis() - sent.back().ms < 120) { sent.back().ms = millis(); return; }
    sent.push_back({millis(), f.action, f.mask});
  };
}
static void run(uint32_t ms) { const uint32_t end = millis() + ms; while (static_cast<int32_t>(millis() - end) < 0) loop(); }
static int moves(uint16_t mask) {  // Up or Down frames that reached any of these channels
  int n = 0;
  for (const Sent& s : sent) n += s.action != aok::Action::Stop && (s.mask & mask);
  return n;
}
static uint16_t moved() { uint16_t m = 0; for (const Sent& s : sent) if (s.action != aok::Action::Stop) m |= s.mask; return m; }

// ---- web requests
static std::string cookie;
struct Reply { int code; std::string body; };
static std::shared_ptr<FakeSocket> request(const std::string& raw, uint32_t usPerByte = 0) {
  auto s = std::make_shared<FakeSocket>();
  uint64_t t = fake::us;
  for (char c : raw) s->in.push_back({t += usPerByte, c});
  WiFiServer::next = s;
  return s;
}
static std::string head(const std::string& method, const std::string& path, size_t len, const char* type = "application/json") {
  return method + " " + path + " HTTP/1.1\r\nHost: 192.0.2.10\r\nX-Bridge: 1\r\nCookie: bbs=" + cookie + "\r\nContent-Type: " + type +
         "\r\nContent-Length: " + std::to_string(len) + "\r\n\r\n";
}
static Reply answer(const std::shared_ptr<FakeSocket>& s) {
  for (int k = 0; k < 20 && WiFiServer::next; ++k) loop();
  loop();
  const size_t cut = s->out.find("\r\n\r\n");
  return {s->out.size() > 12 ? std::atoi(s->out.c_str() + 9) : 0, cut == std::string::npos ? "" : s->out.substr(cut + 4)};
}
static Reply http(const std::string& method, const std::string& path, const std::string& body = "", const char* type = "application/json") {
  return answer(request(head(method, path, body.size(), type) + body));
}
static bool has(const Reply& r, const char* text) { return r.body.find(text) != std::string::npos; }

// ---- a bridge with four blinds, a group of 1-3 and a learned remote
static void fresh(bool password = true) {
  sent.clear();
  Preferences::kv.clear();
  net = NetCfg(); pins = Pins(); remote = RemoteCfg();
  for (auto& s : st) s = BlindState();
  windActive = false; sceneCount = scheduleCount = 0; repeatPayload = 0; pressActive = false; rebootPending = false; calIndex = -1;
  pairChannel = 0; mqtt.up = false; lastMqttTryMs = 0; WiFi.st = WL_CONNECTED; ESP.restarted = false;
  remote.have[0] = remote.have[1] = remote.have[2] = true;
  remote.prefix = 0xA1B2C3; remote.remoteId = 0x3F;
  remote.base[0] = 0xF42A; remote.base[1] = 0xBCF2; remote.base[2] = 0xDC12;
  blindCount = 0;
  JsonDocument d; String err;
  deserializeJson(d, R"([{"name":"A","channels":"1"},{"name":"B","channels":"2"},{"name":"C","channels":"3"},{"name":"D","channels":"4"},
    {"name":"Group","channels":"1,2,3"}])");
  CHECK(blindsFromJson(d.as<JsonArrayConst>(), err));
  for (size_t i = 0; i < blindCount; ++i) { cfg[i].openMs = cfg[i].closeMs = 10000; st[i].position = st[i].startPos = st[i].target = 100; }
  cookie = std::string(64, 'a');
  if (password) {
    net.authSalt = "00112233445566778899aabbccddeeff"; net.authKey = String(std::string(64, 'b').c_str());
    sessions.clear();
    sessions.add(tokenHash(cookie.c_str()).c_str(), false, millis(), 0);
  }
  run(5);
}
static bool command(int i, const char* cmd) { String e; return handleBlindCommand(i, cmd, "web", e); }
static bool all(const char* cmd) { String e; return allBlinds(cmd, "web", e); }
static bool near(int a, int b) { return std::abs(a - b) <= 6; }  // sending the Stop takes about half a second
enum { A, B, C, D, Group };

static void testStop() {
  // a reversal waits 0.7 s before it moves; every way of saying Stop has to cancel it
  const uint16_t ch1 = 1, group = 7;
  auto reversing = [&](int i) { fresh(); command(i, "CLOSE"); run(3000); command(i, "OPEN"); CHECK(st[i].pending == 100); sent.clear(); };
  reversing(A); command(A, "STOP"); run(3000); CHECK(moves(ch1) == 0);
  reversing(A); all("STOP"); run(3000); CHECK(moves(ch1) == 0);
  reversing(A); command(Group, "STOP"); run(3000); CHECK(moves(ch1) == 0);
  reversing(Group); command(A, "STOP"); run(3000); CHECK(moves(ch1) == 0);
  reversing(Group); all("STOP"); run(3000); CHECK(moves(group) == 0);
  { reversing(A); String e; CHECK(channelCommand("1:STOP", "web", e)); run(3000); CHECK(moves(ch1) == 0); }
  reversing(A); CHECK(http("POST", "/api/test", R"({"channels":"1","action":"stop"})").code == 200); run(3000); CHECK(moves(ch1) == 0);
  reversing(A); onPayload(aok::makePayload(remote.prefix, remote.remoteId, 1, remote.base[2])); run(3000); CHECK(moves(ch1) == 0);  // hand remote
  reversing(A); remote.listen = false; onPayload(aok::makePayload(remote.prefix, remote.remoteId, 1, remote.base[2])); run(3000); CHECK(moves(ch1) == 0);
  // Stop on one blind leaves another blind's queued move alone
  reversing(A); command(B, "STOP"); run(3000); CHECK(moves(ch1) == 1);

  // a move to 30% from an unknown position runs to an end first, then on
  for (int how = 0; how < 3; ++how) {
    fresh(); st[A].position = st[A].startPos = -1;
    command(A, "30"); CHECK(st[A].after == 30); run(2000); sent.clear();
    if (how == 0) all("STOP"); else if (how == 1) command(Group, "STOP"); else onPayload(aok::makePayload(remote.prefix, remote.remoteId, 1, remote.base[2]));
    run(20000); CHECK(moves(ch1) == 0);
  }
  // the queue is dropped even when the Stop itself can't be sent
  reversing(A); remote.have[2] = false; all("STOP"); run(3000); CHECK(moves(ch1) == 0);
  // the repeater holds a hand remote press for half a second: a Stop from the page in between wins
  fresh(); remote.repeat = true; onPayload(aok::makePayload(remote.prefix, remote.remoteId, 1, remote.base[0])); run(100);
  command(A, "STOP"); sent.clear(); run(2000); CHECK(moves(ch1) == 0);
  // and with no Stop it still repeats
  fresh(); remote.repeat = true; onPayload(aok::makePayload(remote.prefix, remote.remoteId, 1, remote.base[0])); run(2000); CHECK(moves(ch1) == 1);
  // a wind alarm drops a queued opening of the awning it closes
  fresh(); cfg[A].deviceClass = "awning"; st[A].position = st[A].startPos = 5; command(A, "CLOSE"); run(100);
  st[A].startMs = millis() - 499; command(A, "OPEN"); st[A].position = st[A].startPos = 0; sent.clear(); setWind(true); run(3000);
  CHECK(moves(ch1) == 0 || sent.back().action == aok::Action::Close);
}

static void testGroups() {
  String e;
  // one member locked: the others move, it stays, and the reply names it
  fresh(); setLock(B, true, false);
  CHECK(handleBlindCommand(Group, "CLOSE", "web", e)); run(12000);
  CHECK(moved() == 0b101); CHECK(std::string(e.c_str()) == "left out: B (locked)");
  CHECK(st[A].position == 0 && st[B].position == 100 && st[C].position == 0);
  CHECK(has(http("POST", "/api/command", R"({"id":"group","cmd":"OPEN"})"), "\"note\":\"left out: B (locked)\""));
  // every member held: refused, nothing sent
  fresh(); for (int k : {A, B, C}) setLock(k, true, false);
  CHECK(!command(Group, "CLOSE")); run(1000); CHECK(sent.empty());
  // the group itself locked stops the group, not its members
  fresh(); setLock(Group, true, false); CHECK(!command(Group, "CLOSE")); CHECK(command(A, "CLOSE")); CHECK(moved() == 1);
  // an open window only holds back closing; a motor wired the other way round closes on Up
  fresh(); st[C].interlock = true; for (int k : {A, B, C, Group}) st[k].position = st[k].startPos = 50;
  command(Group, "OPEN"); CHECK(moved() == 0b111);
  fresh(); st[C].interlock = true; command(Group, "CLOSE"); CHECK(moved() == 0b011);
  fresh(); st[C].interlock = true; cfg[C].invert = true; for (int k : {A, B, C, Group}) st[k].position = st[k].startPos = 50;
  command(Group, "OPEN"); CHECK(moved() == 0b011);
  // an awning in for wind stays in, and the group's own Stop part way doesn't reach it
  fresh(); cfg[C].deviceClass = "awning"; st[C].position = st[C].startPos = 0; setWind(true); sent.clear();
  command(Group, "50"); run(12000); CHECK(moved() == 0b011);
  for (const Sent& s : sent) CHECK(!(s.mask & 0b100));
  CHECK(near(st[A].position, 50) && st[C].position == 0);
  // the wind alarm comes while the group is on its way: the awning turns back and is left to finish
  fresh(); cfg[C].deviceClass = "awning"; for (int k : {A, B, C, Group}) st[k].position = st[k].startPos = 0;
  command(Group, "80"); run(3000); sent.clear(); setWind(true); run(20000);
  bool closing = false;
  for (const Sent& s : sent) { if (s.mask == 0b100 && s.action == aok::Action::Close) closing = true; else if (closing) CHECK(!(s.mask & 0b100)); }
  CHECK(closing && st[C].position == 0 && near(st[A].position, 80));
  // Stop always goes to every channel of the group, held or not
  fresh(); command(Group, "CLOSE"); run(1000); setLock(B, true, false); sent.clear(); command(Group, "STOP");
  CHECK(!sent.empty() && sent.back().mask == 0b111 && sent.back().action == aok::Action::Stop);
  // a reversal checks again after its pause
  fresh(); command(Group, "CLOSE"); run(3000); command(Group, "OPEN"); setLock(B, true, false); sent.clear(); run(3000); CHECK(moved() == 0b101);
  // a group whose members were taken along by a bigger one still gets its Stop before reversing
  fresh(); cfg[D].mask = 0b11; command(Group, "CLOSE"); run(3000); sent.clear(); command(D, "OPEN");
  CHECK(!sent.empty() && sent[0].action == aok::Action::Stop && sent[0].mask == 0b11);
  // all blinds, raw channels and the setup test follow the same rule
  fresh(); setLock(B, true, false); e = ""; CHECK(allBlinds("CLOSE", "web", e)); CHECK(moved() == 0b1101); CHECK(e.indexOf("B (locked)") >= 0);
  fresh(); st[B].interlock = true; e = ""; CHECK(channelCommand("1,2:CLOSE", "web", e)); CHECK(moved() == 1);
  fresh(); setLock(B, true, false); CHECK(http("POST", "/api/test", R"({"channels":"2","action":"close"})").code == 400); CHECK(sent.empty());
  // a scene moves what it can
  fresh(); setLock(B, true, false); sceneCount = 1; scenes[0].id = "s"; scenes[0].name = "S"; scenes[0].count = 1; scenes[0].items[0].id = "group"; scenes[0].items[0].position = 0;
  CHECK(runScene("s", "web", e)); CHECK(moved() == 0b101);
}

int main() {
  listen();
  setup();
  testStop();
  testGroups();
  if (failures) { std::printf("%d failed\n", failures); return 1; }
  std::printf("bridge ok\n");
  return 0;
}
