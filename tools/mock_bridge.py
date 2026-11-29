# Local mock of the bridge API for testing ui/index.html in a browser.
# python3 tools/mock_bridge.py [port] [password]   then open http://localhost:8099
# The sign-in works like the firmware's (aok_auth.h); with no password given it's "blinds-demo",
# and "-" starts with none set.
import hashlib, hmac, json, os, secrets, sys, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse, parse_qs

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
T0 = time.time()
names = ["Lounge left", "Lounge right", "Kitchen", "Study", "Bedroom", "Dining"]
rooms = ["Lounge", "Lounge", "Kitchen", "Study", "Bedroom", ""]
REV = [1]
NET = dict(brand="A-OK", tz="", tz_name="", extra_hosts="", resync_after=10, resync_through=False)
blinds = [dict(id=n.lower().replace(" ", "_"), name=n, channels=str(i + 1), open_ms=24000 + i * 900, close_ms=22000 + i * 700,
               invert=False, favourite=(40 if i == 0 else -1), device_class="shade", room=rooms[i]) for i, n in enumerate(names)]
blinds.append(dict(id="lounge", name="Lounge (both)", channels="1,2", open_ms=24000, close_ms=22000, invert=False, favourite=-1, device_class="shade", room="Lounge"))
for b in blinds: b["type"] = "aok"
blinds.append(dict(id="bedroom_roller", name="Bedroom roller", type="somfy", channels="", somfy_address="3C7A01", somfy_code=17,
                   somfy_remotes=["0F12AB"], open_ms=21000, close_ms=20000, invert=False, favourite=45, device_class="shade", room="Bedroom"))
SOMFY = dict(status="idle", learning="", mhz=433.42)
state = {b["id"]: dict(pos=[100, 60, 0, 35, 100, -1, 80, 30][i], motion="stopped", start=0, startpos=0, goal=0) for i, b in enumerate(blinds)}
remote = dict(prefix="A1B2C3", remote_id="3F", open="F42A", close="BCF2", stop="DC12", listen=True, seen="1,2,3,4,5,6,7", prog="AC40", own_id="99", own_channels="3", repeat=False, extra=[])
cal = dict(active=False)
AUTO = dict(latitude=-37.81, longitude=144.96,
            scenes=[dict(id="movie", name="Movie", blinds=[dict(id="lounge_left", position=0), dict(id="lounge_right", position=0)])],
            schedules=[dict(enabled=True, days=31, when="time", minutes=420, target="all", action="OPEN"),
                       dict(enabled=True, days=127, when="sunset", minutes=15, target="scene:movie", action="OPEN")])
locks = set()
blinds[2]["presets"] = [dict(name="Privacy", position=30), dict(name="Half", position=50)]
cal_hist = [dict(name="Kitchen", direction="close", ms=22140, previous_ms=30000, when=int(T0) - 3600)]
logs = []
ITER = 10000
PW = sys.argv[2] if len(sys.argv) > 2 else "blinds-demo"
AUTH = dict(salt=b"", key=b"")
if PW != "-":
    AUTH["salt"] = secrets.token_bytes(16)
    AUTH["key"] = hashlib.pbkdf2_hmac("sha256", PW.encode(), AUTH["salt"], ITER)
SESSIONS, NONCES, FAILS = set(), {}, [0, 0.0]
def backoff(f): return 0 if f < 5 else min(30 << min(f - 5, 5), 900)
def log(level, text):
    logs.append(dict(seq=len(logs) + 1, ms=int((time.time() - T0) * 1000), level=level, text=text, when=int(time.time())))
log("I", "Motolux Blind Bridge 1.1.0 started (7 blinds, reset reason 1)")
log("I", "CC1101 radio ready at 433.92 MHz")
log("I", "Wi-Fi connected to HomeWiFi, IP 192.168.0.150, signal -58 dBm")
log("W", "MQTT 192.168.0.202:1883: broker not reachable (code -2)")
log("I", "MQTT connected to 192.168.0.202:1883")
frames = [
    dict(protocol="somfy", ago_s=2, payload="A7F3127D0A9B21", address="0F12AB", rolling_code=233, action="down", matched=True, repeats=4, kind="down"),
    dict(ago_s=4, payload="A1B2C33F0001F42A", remote_id="3F", prefix="A1B2C3", channels="1", action="open", matched=True, repeats=3, kind="up", code="F4"),
    dict(ago_s=40, payload="A1B2C33F0002DB11", remote_id="3F", prefix="A1B2C3", channels="2", action="unknown", matched=True, repeats=1, kind="release", code="DB"),
    dict(ago_s=95, payload="0F0E0D7A0004BC10", remote_id="7A", prefix="0F0E0D", channels="3", action="close", matched=False, repeats=2, kind="down", code="BC"),
    dict(ago_s=300, payload="A1B2C33F0004AC00", remote_id="3F", prefix="A1B2C3", channels="4", action="unknown", matched=True, repeats=1, kind="program", code="AC"),
    dict(ago_s=420, payload="A1B2C33F00049900", remote_id="3F", prefix="A1B2C3", channels="4", action="unknown", matched=True, repeats=1, kind="other", code="99"),
]

def travel(b, m): return b["open_ms"] if m == "opening" else b["close_ms"]
def cur(b):
    s = state[b["id"]]
    if s["motion"] == "stopped": return s["pos"]
    d = (time.time() - s["start"]) * 1000 * 100 / travel(b, s["motion"])
    p = s["startpos"] + d if s["motion"] == "opening" else s["startpos"] - d
    if (s["motion"] == "opening" and p >= s["goal"]) or (s["motion"] == "closing" and p <= s["goal"]):
        s["pos"] = s["goal"]; s["motion"] = "stopped"; return s["pos"]
    return int(p)

def move(b, target):
    s = state[b["id"]]; p = cur(b)
    if p < 0: p = 0 if target == 100 else 100
    if target == p: return
    s.update(startpos=p, start=time.time(), goal=target, motion="opening" if target > p else "closing")
    log("I", f"Sent {'Up' if target > p else 'Down'} on channel {b['channels']}")

def full_state():
    out = dict(fw="1.3.0", rev=REV[0], brand=NET["brand"], uptime=int(time.time() - T0) + 7300, heap=181234, reset_reason=1, time=int(time.time()), log_seq=len(logs),
               wifi=dict(connected=True, ssid="HomeWiFi", ip="192.168.0.150", rssi=-58, ap=False, hostname="aok-blinds"),
               mqtt=dict(configured=True, connected=True, state=0),
               radio=dict(ready=True, overflow=0, mhz=433.92, rx_mhz=433.67, rx_bw=812, last_tx_ago_s=12, last_rx_ago_s=4), somfy=SOMFY,
               remote=dict(remote, timings={}, complete=True, learning=False, learn_status="complete"),
               blinds=[], frames=frames, cal_history=cal_hist, safe_mode=False, wind=False,
               scenes=[dict(id=x["id"], name=x["name"]) for x in AUTO["scenes"]],
               calibration=dict(cal, elapsed_ms=int((time.time() - cal.get("t", 0)) * 1000)) if cal["active"] else dict(active=False))
    for b in blinds:
        s = state[b["id"]]; p = cur(b)
        o = dict(b, position=p, motion=s["motion"], target=s["goal"], source="web", group="," in (b.get("channels") or ""),
                 locked=b["id"] in locks, window_open=b["id"] == "study", wind=False)
        if s["motion"] != "stopped":
            o["rate"] = 100000 / travel(b, s["motion"]); o["goal"] = s["goal"]
        out["blinds"].append(o)
    return out

class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def cookie(self):
        for part in (self.headers.get("Cookie") or "").split(";"):
            k, _, v = part.strip().partition("=")
            if k == "bbs": return v
        return ""
    def signed_in(self): return hashlib.sha256(self.cookie().encode()).hexdigest() in SESSIONS
    def gate(self, path):
        # same order as the firmware: own page for POSTs, then a signed-in browser once a password is set
        if self.command == "POST" and self.headers.get("X-Bridge") != "1": self.send(403, {"ok": False, "error": "refused: requests must come from the bridge's own page"}); return False
        if not AUTH["key"] or path in ("/", "/api/login", "/api/logout") or self.signed_in(): return True
        self.send(401, {"ok": False, "error": "sign in first", "login": True}); return False
    def proof_ok(self, nonce, proof):
        wait = backoff(FAILS[0]) - (time.time() - FAILS[1])
        if FAILS[0] >= 5 and wait > 0: self.send(429, {"ok": False, "error": f"too many wrong passwords: try again in {int(wait) + 1} s", "retry_after": int(wait) + 1}); return False
        if NONCES.pop(nonce, 0) < time.time() - 120: self.send(401, {"ok": False, "error": "the sign-in timed out: try again"}); return False
        if hmac.compare_digest(hmac.new(AUTH["key"], nonce.encode(), "sha256").hexdigest(), proof): FAILS[0] = 0; return True
        FAILS[0] += 1; FAILS[1] = time.time()
        r = {"ok": False, "error": "wrong password"}
        if backoff(FAILS[0]): r["retry_after"] = backoff(FAILS[0])
        self.send(401, r); return False
    def session(self, extra=None):
        t = secrets.token_hex(32); SESSIONS.add(hashlib.sha256(t.encode()).hexdigest())
        return [("Set-Cookie", f"bbs={t}; Path=/; HttpOnly; SameSite=Strict" + ("; Max-Age=2592000" if extra else ""))]
    def send(self, code, body, ctype="application/json", headers=()):
        data = body if isinstance(body, bytes) else json.dumps(body).encode()
        self.send_response(code); self.send_header("Content-Type", ctype); self.send_header("Content-Length", str(len(data)))
        for k, v in headers: self.send_header(k, v)
        self.end_headers(); self.wfile.write(data)
    def do_GET(self):
        u = urlparse(self.path); q = parse_qs(u.query)
        if not self.gate(u.path): return
        if u.path == "/": return self.send(200, open(os.path.join(ROOT, "ui", "index.html"), "rb").read(), "text/html", [("X-Frame-Options", "DENY")])
        if u.path == "/api/login":
            r = dict(admin_set=bool(AUTH["key"]), signed_in=self.signed_in(), brand=NET["brand"])
            if AUTH["key"]:
                n = secrets.token_hex(16); NONCES[n] = time.time()
                r.update(salt=AUTH["salt"].hex(), iterations=ITER, nonce=n)
            return self.send(200, r)
        if u.path == "/api/state":
            st = full_state(); st["admin_set"] = bool(AUTH["key"])
            if AUTH["key"]: st["ws_token"] = "mock"
            if "lite" in q: st.pop("frames"); st.pop("cal_history")
            return self.send(200, st)
        if u.path == "/api/backup": return self.send(200, dict(app="aok-blind-bridge", version="1.2.0", remote=remote, blinds=blinds))
        if u.path == "/api/config":
            return self.send(200, dict(network=dict(ssid="HomeWiFi", pass_set=True, hostname="aok-blinds", admin_set=bool(AUTH["key"]), mqtt_host="192.168.0.202",
                mqtt_port=1883, mqtt_user="mqtt", mqtt_pass_set=True, base_topic="aok_blinds", discovery_prefix="homeassistant", **NET),
                pins=dict(sck=18, miso=19, mosi=23, cs=5, gdo0=12, gdo2=27, led=2, mhz=433.92, pa_dbm=10), remote=remote, blinds=blinds))
        if u.path == "/api/automation": return self.send(200, dict(AUTO, sunrise=363, sunset=1215, wind=False))
        if u.path == "/api/log":
            after = int(q.get("after", ["0"])[0])
            return self.send(200, dict(seq=len(logs), lines=[l for l in logs if l["seq"] > after]))
        if u.path == "/api/mqtt/discover":
            return self.send(200, dict(brokers=[dict(host="homeassistant.local", ip="192.168.0.202", port=1883, what="Home Assistant")]))
        if u.path == "/api/scan": return self.send(200, dict(scanning=False, networks=[dict(ssid="HomeWiFi", rssi=-55, secure=True), dict(ssid="Telstra1234", rssi=-77, secure=True)]))
        self.send(404, {"ok": False})
    def do_POST(self):
        n = int(self.headers.get("Content-Length", 0)); body = json.loads(self.rfile.read(n) or b"{}")
        p = urlparse(self.path).path
        if not self.gate(p): return
        if p == "/api/login":
            if not AUTH["key"]: return self.send(409, {"ok": False, "error": "no password"})
            if not self.proof_ok(body.get("nonce", ""), body.get("proof", "")): return
            log("I", "Signed in from 127.0.0.1"); return self.send(200, {"ok": True}, headers=self.session(body.get("remember")))
        if p == "/api/logout":
            SESSIONS.discard(hashlib.sha256(self.cookie().encode()).hexdigest())
            return self.send(200, {"ok": True}, headers=[("Set-Cookie", "bbs=; Path=/; HttpOnly; SameSite=Strict; Max-Age=0")])
        if p == "/api/mqtt/test":
            ok = body.get("user") == "mqtt"
            return self.send(200, dict(ok=True, connected=ok, state=0 if ok else 5, message="Connected. These settings work." if ok else "The broker rejected the username or password."))
        if p == "/api/network":
            hdrs = []
            if "admin_key" in body and not AUTH["key"]:
                AUTH.update(salt=bytes.fromhex(body["admin_salt"]), key=bytes.fromhex(body["admin_key"])); SESSIONS.clear(); hdrs = self.session()
            elif AUTH["key"] and ("admin_wrapped" in body or body.get("admin_clear")):
                if not self.proof_ok(body.get("admin_nonce", ""), body.get("admin_proof", "")): return
                if body.get("admin_clear"): AUTH.update(salt=b"", key=b""); SESSIONS.clear()
                else:
                    pad = hmac.new(AUTH["key"], ("rekey:" + body["admin_nonce"]).encode(), "sha256").digest()
                    AUTH.update(salt=bytes.fromhex(body["admin_salt"]), key=bytes(a ^ b for a, b in zip(bytes.fromhex(body["admin_wrapped"]), pad)))
                    SESSIONS.clear(); hdrs = self.session()
            for k in ("brand", "tz", "tz_name", "extra_hosts", "resync_after", "resync_through"):
                if k in body: NET[k] = body[k]
            log("I", "Network settings saved"); return self.send(200, {"ok": True, "rebooting": False}, headers=hdrs)
        if p == "/api/command" and body["id"] == "all":
            for b in blinds:
                if "," in b["channels"]: continue
                if body["cmd"] == "OPEN": move(b, 100)
                elif body["cmd"] == "CLOSE": move(b, 0)
                else: state[b["id"]].update(pos=cur(b), motion="stopped")
            log("I", f"All blinds: {body['cmd']} (web)"); return self.send(200, {"ok": True})
        if p == "/api/command":
            b = next(x for x in blinds if x["id"] == body["id"]); c = body["cmd"]
            log("I", f"Web page: {b['name']} → {c}")
            if c == "OPEN": move(b, 100)
            elif c == "CLOSE": move(b, 0)
            elif c == "STOP": state[b["id"]].update(pos=cur(b), motion="stopped")
            elif c == "FAVOURITE": move(b, b["favourite"])
            elif c.isdigit(): move(b, int(c))
            elif c in ("SYNC_OPEN", "SYNC_CLOSE"): state[b["id"]].update(pos=100 if c == "SYNC_OPEN" else 0, motion="stopped")
            return self.send(200, {"ok": True})
        if p == "/api/calibrate":
            a = body.get("action")
            if a in ("start_close", "start_open"):
                b = next(x for x in blinds if x["id"] == body["id"])
                cal.update(active=True, id=b["id"], name=b["name"], direction="opening" if a == "start_open" else "closing", t=time.time())
                return self.send(200, {"ok": True})
            if a == "done":
                ms = int((time.time() - cal["t"]) * 1000); b = next(x for x in blinds if x["id"] == cal["id"])
                k = "open_ms" if cal["direction"] == "opening" else "close_ms"; prev = b[k]; b[k] = ms
                cal_hist.append(dict(name=b["name"], direction="open" if k == "open_ms" else "close", ms=ms, previous_ms=prev, when=int(time.time())))
                cal["active"] = False; REV[0] += 1; return self.send(200, {"ok": True, "measured_ms": ms})
            if a == "cancel": cal["active"] = False
            if a == "clear_history": cal_hist.clear()
            return self.send(200, {"ok": True})
        if p == "/api/automation":
            AUTO.update(body)
            for i, sc in enumerate(AUTO["scenes"]): sc.setdefault("id", sc["name"].lower().replace(" ", "_") or f"scene{i}")
            REV[0] += 1; return self.send(200, {"ok": True})
        if p == "/api/freqscan":
            time.sleep(1); return self.send(200, dict(best_mhz=433.95, best_rssi=-52, current_mhz=433.92, points=[]))
        if p == "/api/pair": return self.send(200, {"ok": True})
        if p == "/api/somfy":
            SOMFY["learning"] = body.get("id", "") if body["action"] == "learn" else ""
            SOMFY["status"] = f"{body['action']} for {body.get('id', '')}"
            log("I", "Somfy: " + SOMFY["status"]); REV[0] += 1; return self.send(200, {"ok": True})
        if p == "/api/lock":
            (locks.add if body.get("locked") else locks.discard)(body["id"]); return self.send(200, {"ok": True})
        if p == "/api/blinds":
            blinds[:] = body["blinds"]
            for b in blinds:
                b.setdefault("id", b["name"].lower().replace(" ", "_"))
                if b.get("type") == "somfy": b.setdefault("somfy_address", "3C7A02"); b.setdefault("somfy_code", 1); b["channels"] = ""
                state.setdefault(b["id"], dict(pos=-1, motion="stopped", start=0, startpos=0, goal=0))
            return self.send(200, {"ok": True})
        self.send(200, {"ok": True})

port = int(sys.argv[1]) if len(sys.argv) > 1 else 8099
ThreadingHTTPServer(("127.0.0.1", port), H).serve_forever()
