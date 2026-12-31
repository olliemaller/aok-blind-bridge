// Runs the whole of src/main.cpp on a computer: real web requests go through the framework's own
// WebServer, and what the radio sends is read back from the pin. Needs the libraries PlatformIO
// has installed, so run it after a build: test/run_bridge.sh
#ifdef USE_ETH  // the WT32-ETH01's wiring, as in platformio.ini
#define DEFAULT_PIN_SCK 14
#define DEFAULT_PIN_MISO 35
#define DEFAULT_PIN_MOSI 15
#define DEFAULT_PIN_CS 4
#define DEFAULT_PIN_GDO0 32
#define DEFAULT_PIN_GDO2 33
#define DEFAULT_PIN_LED -1
#endif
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
  const uint32_t t = millis();
  while (WiFiServer::next || (s.use_count() > 1 && millis() - t < 60000)) loop();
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

static void testRequests() {
  fresh();
  uint32_t t = millis();
  const auto took = [&] { const uint32_t ms = millis() - t; t = millis(); return ms; };
  const std::string cmd = R"({"id":"a","cmd":"CLOSE"})";
  CHECK(http("POST", "/api/command", cmd).code == 200); CHECK(moves(1) == 1);
  // a slow but honest one still works
  fresh(); CHECK(answer(request(head("POST", "/api/command", cmd.size()) + cmd, 5000)).code == 200);
  took();
  // too large, or saying it will be
  CHECK(http("POST", "/api/command", std::string(100000, ' ')).code == 413); CHECK(took() < 1000);
  CHECK(answer(request(head("POST", "/api/command", 2000000000) + "{")).code == 408); CHECK(took() < 7000);
  // one that dribbles on: a timed Stop still goes out on time, and the page answers again after
  fresh(); command(A, "85"); sent.clear(); const uint32_t moveStart = millis();
  { auto s = request(head("POST", "/api/command", 1000)); for (int k = 1; k < 200; ++k) s->in.push_back({fake::us + k * 900000ull, ' '});
    t = millis(); CHECK(answer(s).code == 408); CHECK(took() < 7000); }
  CHECK(!sent.empty() && sent[0].action == aok::Action::Stop && sent[0].ms - moveStart < 2600);
  // headers without an end, a form that never closes, thousands of arguments
  CHECK(answer(request("GET / HTTP/1.1\r\nX: " + std::string(100000, 'a'))).code == 413); CHECK(took() < 1000);
  { std::string many = "GET /?"; for (int k = 0; k < 5000; ++k) many += "a&"; CHECK(answer(request(many + " HTTP/1.1\r\n\r\n")).code == 413); }
  CHECK(answer(request(head("POST", "/api/command", 5000, "multipart/form-data; boundary=x") + "--x\r\nContent-Disposition: form-data; name=\"a\"\r\n\r\nb")).code == 415);
  CHECK(answer(request(head("POST", "/update", 5000, "multipart/form-data; boundary=x") + "--x\r\n")).code == 415); CHECK(took() < 1000);
  // the browser goes away half way
  { auto s = request(head("POST", "/api/command", 1000) + "{"); s->open = false; answer(s); CHECK(took() < 1000); }
  CHECK(http("GET", "/api/state").code == 200);
}

static std::string image(const std::string& marks, char chip = aok::kChipId, size_t size = 300000) {
  std::string s(size, '\0');
  s[0] = '\xE9'; s[12] = chip; s.replace(32, 4, "\x32\x54\xCD\xAB");
  s.replace(HTTP_RAW_BUFLEN - 5, marks.size(), marks);  // across two chunks
  return s;
}
static Reply flash(const std::string& file) { const Reply r = http("POST", "/update", file, "application/octet-stream"); return r; }

static void testUpdate() {
  fresh();
  const std::string good = image(aok::kBuildMark);
  Reply r = flash(good); CHECK(r.code == 200 && Update.activated && Update.data == good && rebootPending);
  const auto refused = [&](const std::string& f, const char* why) { fresh(); Update = FakeUpdate(); r = flash(f); CHECK(r.code == 500 && has(r, why)); CHECK(!Update.activated && !rebootPending); };
  refused("hello", "isn't ESP32 firmware");
  refused(std::string(300000, '\xFF'), "isn't ESP32 firmware");
  refused("", "isn't ESP32 firmware");
  { std::string boot = image(aok::kBuildMark); boot[32] = boot[33] = '\xFF'; refused(boot, "isn't ESP32 firmware"); }
  refused(image(aok::kBuildMark, 5), "another chip");
  refused(image("aok-blind-bridge build:ota_other;"), "another board");
  refused(image("some other project"), "isn't for this bridge");
  // releases before the build mark can still go back on
  fresh(); CHECK(flash(image(std::string("https://github.com/olliemaller/aok-blind-bridge") + (aok::otaKey() == "ota_eth" ? " Ethernet up, IP %s" : ""))).code == 200);
  // Wi-Fi drops out for a few seconds: carries on. The browser goes away: nothing is activated.
  fresh(); { auto s = request(head("POST", "/update", good.size(), "application/octet-stream") + good); for (size_t k = 100000; k < s->in.size(); ++k) s->in[k].first += 6000000; CHECK(answer(s).code == 200); }
  fresh(); Update = FakeUpdate(); { auto s = request(head("POST", "/update", good.size(), "application/octet-stream") + good.substr(0, 90000)); s->open = false; answer(s); CHECK(!Update.activated && !Update.running); }
  // not signed in: turned away before anything is written, and at once
  for (bool password : {true, false}) { fresh(password); cookie = "x"; Update = FakeUpdate(); r = flash(good); CHECK(r.code == 401 && Update.data.empty() && !Update.running); }
  // a blind on its way still gets its Stop
  fresh(); command(A, "50"); sent.clear(); { auto s = request(head("POST", "/update", good.size(), "application/octet-stream") + good, 30); CHECK(answer(s).code == 200); } CHECK(!sent.empty() && sent[0].action == aok::Action::Stop && near(st[A].position, 50));
}

static void testCodes() {
  const auto codes = [] {
    const std::string all = http("GET", "/api/state").body + http("GET", "/api/config").body + http("GET", "/api/log").body + http("GET", "/api/log?format=text").body;
    int n = 0;
    for (const char* c : {"A1B2C3", "F42A", "BCF2", "DC12", "123ABC", "0D0E0F", "somfy_code", "own_codes\":[\"", "payload"}) n += all.find(c) != std::string::npos;
    return n;
  };
  const auto setUp = [](bool password) {
    fresh(password);
    cfg[D].somfy = true; cfg[D].mask = 0; cfg[D].somfyAddr = 0x123ABC; cfg[D].somfyRemote[0] = 0x0D0E0F; cfg[D].somfyRemoteCount = 1;
    remote.ownId = 0x99; remote.ownPrefix = 0xA1B2C3; remote.haveProg = true; remote.progBase = 0xAC01;
    onPayload(aok::makePayload(remote.prefix, remote.remoteId, 1, remote.base[0]));
    command(D, "CLOSE");
  };
  setUp(false); CHECK(codes() == 0);
  CHECK(has(http("GET", "/api/state"), "\"complete\":true") && has(http("GET", "/api/state"), "\"frames\":[]"));
  CHECK(http("GET", "/api/backup").code == 403);
  WebSocketsServer::clients = 1; WebSocketsServer::last.clear(); run(6000); WebSocketsServer::clients = 0;
  CHECK(!WebSocketsServer::last.empty() && WebSocketsServer::last.find("A1B2C3") == std::string::npos && WebSocketsServer::last.find("123ABC") == std::string::npos);
  setUp(true); CHECK(codes() >= 8);
  cookie = "x"; CHECK(http("GET", "/api/state").code == 401);
}

static void testMqtt() {
  const auto broker = [] { fresh(); net.mqttHost = "broker.example"; net.mqttUser = "sam"; net.mqttPass = "old-pass"; run(10); };
  // the old password never goes to a new address, whichever way the address changes
  broker(); CHECK(PubSubClient::lastPass == "old-pass");
  Reply r = http("POST", "/api/network", R"({"mqtt_host":"192.0.2.66"})");
  CHECK(r.code == 400 && has(r, "enter the MQTT password again") && net.mqttHost == "broker.example" && net.mqttPass == "old-pass");
  CHECK(http("POST", "/api/network", R"({"mqtt_host":"192.0.2.66","mqtt_user":""})").code == 200 && !net.mqttPass.length());
  CHECK(http("POST", "/api/network", R"({"mqtt_user":"sam"})").code == 200); run(100); CHECK(PubSubClient::lastHost == "192.0.2.66" && PubSubClient::lastPass.empty());
  broker(); CHECK(http("POST", "/api/network", R"({"mqtt_host":"192.0.2.66","mqtt_pass":"new-pass"})").code == 200); run(100); CHECK(PubSubClient::lastPass == "new-pass");
  broker(); CHECK(http("POST", "/api/network", R"({"mqtt_host":"broker.example","mqtt_port":1884})").code == 200 && net.mqttPass == "old-pass");
  broker(); PubSubClient::tries = 0; CHECK(http("POST", "/api/mqtt/test", R"({"host":"192.0.2.66","user":"sam"})").code == 400 && !PubSubClient::tries);
  CHECK(http("POST", "/api/mqtt/test", R"({"host":"broker.example","user":"sam"})").code == 200 && PubSubClient::lastPass == "old-pass");
  broker(); r = http("POST", "/api/restore", R"({"app":"aok-blind-bridge","network":{"mqtt_host":"192.0.2.66","mqtt_user":"sam"}})");
  CHECK(r.code == 200 && has(r, "enter its password") && !net.mqttPass.length());
#ifdef USE_ETH
  // on the cable alone, with the Wi-Fi down
  broker(); mqtt.up = false; lastMqttTryMs = 0; PubSubClient::tries = 0; WiFi.st = WL_DISCONNECTED; ethUp = true; run(100); CHECK(PubSubClient::tries == 1 && mqtt.connected());
  CHECK(http("POST", "/api/mqtt/test", "{}").code == 200);
  mqtt.up = false; lastMqttTryMs = 0; ethUp = false; PubSubClient::tries = 0; run(100); CHECK(!PubSubClient::tries);
#endif
}

static void testRestore() {
  fresh();
  cfg[A].room = "Room"; cfg[A].presetPos[0] = 40; cfg[A].presetName[0] = "Half"; cfg[D].somfy = true; cfg[D].mask = 0; cfg[D].somfyAddr = 0x123ABC;
  const std::string good = http("GET", "/api/backup").body;
  const auto swap = [&](const char* from, const char* to) { std::string s = good; const size_t k = s.find(from); CHECK(k != std::string::npos); return s.replace(k, strlen(from), to); };
  fresh(); CHECK(http("POST", "/api/restore", good).code == 200 && rebootPending && blindCount == 5 && cfg[A].room == "Room" && cfg[D].somfyAddr == 0x123ABC);
  CHECK(http("GET", "/api/backup").body.substr(80) == good.substr(80));  // round trip (the start has the time)
  const auto refused = [&](const std::string& file, const char* why) {
    fresh(); Preferences::kv.clear(); const auto before = Preferences::kv;
    const Reply r = http("POST", "/api/restore", file);
    if (r.code != 400 || !has(r, why)) { std::printf("FAIL: wanted \"%s\", got %d %s\n", why, r.code, r.body.c_str()); ++failures; }
    CHECK(!rebootPending && Preferences::kv == before && blindCount == 5 && cfg[A].name == "A" && !cfg[D].somfy);
  };
  const std::string gdo0 = "\"gdo0\":" + std::to_string(pins.gdo0);
  refused("{}", "isn't a blind bridge backup");
  refused(swap(gdo0.c_str(), "\"gdo0\":7"), "GPIO 7 can't be used");
  refused(swap(gdo0.c_str(), "\"gdo0\":34"), "input only");
  refused(swap(gdo0.c_str(), ("\"gdo0\":" + std::to_string(pins.sck)).c_str()), "are both on GPIO");
  refused(swap(gdo0.c_str(), "\"gdo0\":\"x\""), "whole number");
#ifdef USE_ETH
  refused(swap(gdo0.c_str(), "\"gdo0\":23"), "GPIO 23 can't be used");
#endif
  refused(swap("\"mhz\":433.92", "\"mhz\":50"), "frequency");
  refused(swap("\"rx_bw\":0", "\"rx_bw\":9000"), "bandwidth");
  refused(swap("\"mqtt_port\":1883", "\"mqtt_port\":70000"), "mqtt_port");
  refused(swap("\"hostname\":\"aok-blinds\"", ("\"hostname\":\"" + std::string(300, 'a') + "\"").c_str()), "hostname");
  refused(swap("\"open\":\"F42A\"", "\"open\":\"nope\""), "open isn't a valid code");
  refused(swap("\"repeats\":8", "\"repeats\":0"), "repeats");
  refused(swap("\"gap\":9790", "\"gap\":99999"), "gap");
  refused(swap("\"open_ms\":10000", "\"open_ms\":5"), "open_ms");
  refused(swap("\"channels\":\"2\"", "\"channels\":\"77\""), "at least one channel");
  refused(swap("\"somfy_address\":\"123ABC\"", "\"somfy_address\":\"123XYZ\""), "somfy_address");
  refused(swap("\"schedules\":[]", R"("schedules":[{"when":"time","minutes":5000}])"), "00:00-23:59");
  refused(swap("\"blinds\":[", "\"blinds\":5,\"x\":["), "blinds is damaged");
  { std::string many = R"({"app":"aok-blind-bridge","blinds":[)"; for (int k = 0; k < 17; ++k) many += std::string(k ? "," : "") + R"({"name":"A","channels":"1"})"; refused(many + "]}", "maximum 16 blinds"); }
  // more than the flash store takes in one go: said, instead of lost at the next restart
  { std::string big = R"({"blinds":[)"; for (int k = 0; k < 16; ++k) big += std::string(k ? "," : "") + "{\"name\":\"" + std::string(60, 'a') + "\",\"channels\":\"1\",\"room\":\"" + std::string(60, 'b') + "\"}";
    fresh(); CHECK(has(http("POST", "/api/blinds", big + "]}"), "too much to save") && blindCount == 5); }
  // the wiring form uses the same check
  fresh(); CHECK(http("POST", "/api/pins", R"({"gdo0":6})").code == 400 && !rebootPending); CHECK(http("POST", "/api/pins", R"({"mhz":433.9,"led":-1})").code == 200 && rebootPending);
}

static void testOverlaps() {
  const auto hand = [](uint16_t mask, int button) { onPayload(aok::makePayload(remote.prefix, remote.remoteId, mask, remote.base[button])); };
  const auto awning = [] { fresh(); cfg[C].deviceClass = "awning"; for (int k : {A, B, C, Group}) st[k].position = st[k].startPos = 0; };
  // the wind alarm around the moment the group's own timed Stop is due
  for (uint32_t ms = 6500; ms <= 8500; ms += 50) {
    awning(); command(Group, "80"); run(ms); setWind(true); run(20000);
    if (estimate(C) != 0 || st[C].motion != Motion::Stopped) { std::printf("FAIL: wind at %u ms leaves the awning at %d\n", ms, estimate(C)); ++failures; }
  }
  // Up on the hand remote in the pause before the awning comes in: it still comes in
  awning(); command(C, "OPEN"); run(3000); setWind(true); run(100); hand(0b100, 0); run(20000); CHECK(estimate(C) == 0);
  // a Stop for more than the awning, or on the hand remote, keeps the retraction; its own Stop ends it
  for (int how = 0; how < 5; ++how) {
    awning(); command(C, "OPEN"); run(3000); setWind(true); run(100); String e;
    if (how == 0) command(Group, "STOP"); else if (how == 1) all("STOP"); else if (how == 2) channelCommand("3:STOP", "web", e); else if (how == 3) hand(0b100, 2); else command(C, "STOP");
    run(20000);
    CHECK(how == 4 ? near(estimate(C), 30) : estimate(C) == 0);
    CHECK(command(C, "CLOSE")); run(20000); CHECK(estimate(C) == 0); CHECK(!command(C, "OPEN") && !command(C, "50"));
  }
  // stopped while coming in: every way of closing gets it in, locked or not; nothing brings it out
  for (int how = 0; how < 4; ++how) {
    awning(); st[C].position = st[C].startPos = 100; setWind(true); run(3000); command(C, "STOP"); CHECK(near(estimate(C), 70)); sent.clear(); String e;
    st[C].locked = how & 1;
    if (how == 0) command(C, "CLOSE"); else if (how == 1) command(Group, "CLOSE"); else if (how == 2) all("CLOSE"); else channelCommand("3:CLOSE", "web", e);
    run(20000); CHECK(estimate(C) == 0 && moves(0b100) == 1);
  }
  // a part-way group move, or turning the group round, doesn't stop it on its way in
  for (const char* cmd : {"50", "CLOSE"}) {
    awning(); for (int k : {A, B, C, Group}) st[k].position = st[k].startPos = 100;
    setWind(true); run(1000); command(Group, cmd); run(1000); command(Group, "OPEN"); run(20000); CHECK(estimate(C) == 0 && st[A].position == 100);
  }

  // locked while its group is moving: it stops, whatever the group does next
  for (const char* next : {"30", "100", "0"}) {
    fresh(); command(Group, "50"); run(2000); setLock(B, true, false); command(Group, next); run(15000);
    if (st[B].motion != Motion::Stopped || estimate(B) < 45) { std::printf("FAIL: locked, then group to %s: ends at %d\n", next, estimate(B)); ++failures; }
    int stops = 0; for (const Sent& s : sent) stops += s.action == aok::Action::Stop && (s.mask & 0b010); CHECK(stops >= 1);
    CHECK(near(st[A].position, std::atoi(next)));
  }

  // turned round to a part-way position: the timed Stop comes when it's there, not at once
  fresh(); command(A, "CLOSE"); run(3000); command(A, "90"); run(20000);
  CHECK(sent.size() == 4 && sent[2].action == aok::Action::Open && near((sent[3].ms - sent[2].ms) / 100, 25));

  // a newer move replaces an older one that was waiting
  fresh(); command(A, "CLOSE"); run(3000); command(A, "OPEN"); all("CLOSE"); run(20000); CHECK(estimate(A) == 0);
  fresh(); command(A, "CLOSE"); run(3000); command(A, "OPEN"); command(Group, "CLOSE"); run(20000); CHECK(estimate(A) == 0);
  fresh(); command(A, "CLOSE"); run(3000); command(A, "OPEN"); hand(1, 1); run(20000); CHECK(estimate(A) == 0);
  fresh(); st[A].position = st[A].startPos = -1; command(A, "30"); run(1000); command(Group, "CLOSE"); run(30000); CHECK(estimate(A) == 0);
  fresh(); command(Group, "CLOSE"); run(3000); command(Group, "OPEN"); command(A, "CLOSE"); run(20000); CHECK(estimate(A) == 0 && estimate(B) == 100 && estimate(C) == 100);
  fresh(); remote.repeat = true; hand(1, 0); String e; run(100); channelCommand("1:CLOSE", "web", e); run(20000); CHECK(!sent.empty() && sent.back().action == aok::Action::Close);
}

static void testRepeater() {
  const auto hand = [](uint16_t mask, int button) { onPayload(aok::makePayload(remote.prefix, remote.remoteId, mask, remote.base[button])); };
  const auto stops = [](uint16_t mask) { int n = 0; for (const Sent& s : sent) n += s.action == aok::Action::Stop && s.mask == mask; return n; };
  const auto start = [] { fresh(); remote.repeat = true; };
  // Stop on the hand remote still goes on to the blinds a newer move leaves out, and never to the one it moves
  start(); cfg[C].deviceClass = "awning"; st[C].position = st[C].startPos = 0; command(A, "CLOSE"); command(B, "CLOSE"); command(C, "OPEN"); run(1000); setWind(true); run(300); CHECK(st[C].pending == 0); sent.clear();
  hand(0b111, 2); run(20000); CHECK(stops(0b011) == 1 && stops(0b111) == 0 && estimate(C) == 0);
  start(); command(Group, "CLOSE"); run(2000); sent.clear(); hand(0b111, 2); run(100); command(A, "OPEN"); run(20000); CHECK(stops(0b110) == 1 && stops(0b111) == 0 && moves(1) == 1);
  start(); command(Group, "CLOSE"); run(2000); sent.clear(); hand(0b111, 2); run(100); command(Group, "OPEN"); run(20000); CHECK(stops(0b111) == 0 && moves(0b111) == 1);
  // a blind on its own move, stopped by hand, while the group it's in turns round
  start(); command(Group, "CLOSE"); run(1000); command(A, "50"); run(1000); sent.clear(); hand(1, 2); run(50); command(Group, "OPEN"); run(20000); CHECK(stops(1) == 1 && estimate(A) == 100);
  // Up and Down too, also from another remote, and when the newer command is a Stop
  start(); remote.extraCount = 1; remote.extraPrefix[0] = 0x0A0B0C; remote.extraId[0] = 0x21; sent.clear();
  onPayload(aok::makePayload(0x0A0B0C, 0x21, 0b111, 0xBC44)); const uint64_t rest = aok::makePayload(0x0A0B0C, 0x21, 0b110, 0xBC44); run(100); command(A, "OPEN"); CHECK(repeatPayload == rest); run(20000); CHECK(moves(0b110) == 1);
  // a blind the bridge itself stops, here because it's locked, doesn't get the older press after that
  start(); setLock(B, true, false); hand(0b111, 1); command(Group, "80"); run(20000); CHECK(stops(0b010) == 1 && moves(0b010) == 0);
  start(); hand(0b111, 1); run(100); sent.clear(); command(A, "STOP"); run(20000); CHECK(moves(0b110) == 1 && moves(1) == 0);
}

static void testWindow() {
  const auto window = [](const char* id) { String t = blindTopic(findBlind(id), "interlock"); uint8_t on[] = "ON"; onMqtt(const_cast<char*>(t.c_str()), on, 2); };
  for (const char* id : {"c", "group"}) {  // its own window, and one set on the group it's in
    fresh(); cfg[C].deviceClass = "awning"; command(Group, "CLOSE"); run(500); setWind(true); run(1000); window(id); run(20000);
    CHECK(estimate(C) == 0); int stops = 0; for (const Sent& s : sent) stops += s.action == aok::Action::Stop && (s.mask & 0b100); CHECK(!stops);
  }
  fresh(); command(A, "CLOSE"); run(1000); window("a"); run(20000); CHECK(estimate(A) > 70);
  // the wind drops while the awning waits to come in: a newer move or Stop wins, and without one it still comes in
  for (int how = 0; how < 3; ++how) {
    fresh(); cfg[C].deviceClass = "awning"; st[C].position = st[C].startPos = 0; command(C, "OPEN"); run(3000); setWind(true); run(100); setWind(false);
    if (how == 0) all("OPEN"); else if (how == 1) all("STOP");
    run(20000); CHECK(how == 0 ? estimate(C) == 100 : how == 1 ? near(estimate(C), 30) : estimate(C) == 0);
  }
}

static void testOwnBackup() {
  const auto again = [] { const std::string b = http("GET", "/api/backup").body; const Reply r = http("POST", "/api/restore", b); if (r.code != 200) std::printf("  %s\n", r.body.c_str()); return r.code == 200; };
  std::string cjk; for (int k = 0; k < 40; ++k) cjk += "\xE5\xAF\x9D";
  fresh(); CHECK(http("POST", "/api/blinds", "{\"blinds\":[{\"name\":\"" + cjk + "\",\"room\":\"" + cjk + "\",\"channels\":\"1\",\"favourite\":-7,\"presets\":[{\"name\":\"" + cjk + "\",\"position\":5}]}]}").code == 200); CHECK(again());
  fresh(); CHECK(http("POST", "/api/automation", R"({"scenes":[{"name":")" + cjk + R"(","blinds":[{"id":"a","position":0}]}],"schedules":[]})").code == 200); CHECK(again());
  // what the settings form takes, a backup takes too; what a backup refuses, the form refuses
  fresh(); CHECK(http("POST", "/api/network", R"({"mqtt_host":")" + std::string(200, 'h') + R"(","mqtt_user":")" + std::string(200, 'u') + R"(","base_topic":")" + std::string(200, 'b') + "\"}").code == 200); CHECK(again());
  for (const char* bad : {R"({"mqtt_port":0})", R"({"mqtt_port":70000})", R"({"discovery_prefix":"a/#"})"}) { fresh(); CHECK(http("POST", "/api/network", bad).code == 400); }
  fresh(); CHECK(http("POST", "/api/network", "{\"hostname\":\"" + std::string(256, 'a') + "\"}").code == 400);
  fresh(); CHECK(http("POST", "/api/remote", R"({"action":"save","remote":{"timings":{"repeats":0}}})").code == 400 && remote.timings.repeats == 8);
  // wiring an older version let through, and the bridge is running on
  fresh(); pins.gdo2 = pins.gdo0; pins.paDbm = 30; CHECK(again()); pins = Pins();
}

static void testUnread() {
  // the rest of a refused request is read before the connection closes, or the browser may never see the answer
  fresh(); for (int how = 0; how < 3; ++how) {
    if (how == 2) cookie = "x";
    auto s = request(how == 0 ? head("POST", "/api/command", 60000) + std::string(60000, ' ') : how == 1 ? head("POST", "/update", 5000, "multipart/form-data; boundary=x") + std::string(5000, 'x')
                              : head("POST", "/update", 40000, "application/octet-stream") + std::string(40000, 'x'));
    CHECK(answer(s).code == (how == 0 ? 413 : how == 1 ? 415 : 401)); CHECK(s->pos == s->in.size());
  }
  // but never for long
  fresh(); { auto s = request(head("POST", "/api/command", 60000) + std::string(30000, ' ')); for (int k = 1; k < 400; ++k) s->in.push_back({fake::us + k * 50000ull, ' '});
    const uint32_t t = millis(); CHECK(answer(s).code == 413); CHECK(millis() - t < 1500); }
}

int main() {
  listen();
  setup();
  testStop();
  testGroups();
  testRequests();
  testUpdate();
  testCodes();
  testMqtt();
  testRestore();
  testOverlaps();
  testRepeater();
  testWindow();
  testOwnBackup();
  testUnread();
  if (failures) { std::printf("%d failed\n", failures); return 1; }
  std::printf("bridge ok\n");
  return 0;
}
