#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <LittleFS.h>
#include "../../MotorController/MotorController.h"

// KK3 launcher page. KK2 used these same pins for two LEDs.
// Upper wheel GPIO14 and lower wheel GPIO15 now drive Adafruit 5648 inputs.
// Motor power is 3.3 V from the EKM043. See the KK3 Design Report and BoM.
// 0–100 is PWM duty percent, not measured RPM.
//
// Control model: the first WebSocket client owns the motors. While that
// session is open, HTTP start and speed changes are refused. HTTP stop
// still works. The wheels also stop if the owner disconnects, or if no
// owner frame arrives for CONTROL_TIMEOUT_MS while a run is in progress.

constexpr unsigned long HEARTBEAT_INTERVAL_MS = 500;
constexpr unsigned long CONTROL_TIMEOUT_MS = 2000;
constexpr const char* AP_SSID = "PingPong-ESP32";
constexpr const char* AP_PASSWORD = "pingpong123"; // Change this password before any real deployment.

WebServer server(80);
WebSocketsServer ws(81);
MotorController motors;

// Last percents asked for by the page. These are commands, not pin duties.
// A level update while stopped is stored here and reaches the pins only after start.
int userUpper = 0;
int userLower = 0;
// True only after an explicit start. stopOutputs() clears this before the pins go low.
bool running = false;
// WebSocket client number allowed to start, stop, and change speed. -1 means nobody.
// The first connection wins. Later connections can watch status and nothing else.
int controller = -1;
// millis() of the last accepted frame from the owner, including heartbeats.
unsigned long lastCommand = 0;
unsigned long lastStatusBroadcast = 0;
// Also printed on the first HTTP or WebSocket hit, in case setup() ran
// before the USB CDC port was open and the banner was lost.
bool bootBannerPrinted = false;

void printBootBanner();
void broadcastStatus();

// Immediate stop. Saved slider targets are left alone so the next start
// can reuse them. This path does not use the soft-start ramp.
void stopOutputs() {
  running = false;
  motors.stopAll();
}

// True when this frame's "t" field equals name.
// Frames are short and fixed, so a literal search is enough. This is not
// a JSON parser and must not be reused for free-form text.
bool hasType(const char* body, const char* name) {
  char key[24];
  snprintf(key, sizeof(key), "\"t\":\"%s\"", name);
  return strstr(body, key) != nullptr;
}

// Read one integer field. key is already quoted, for example "\"a\"".
// Accepts only an unsigned integer in 0..100. A missing key, a sign, a
// fraction, or a value above 100 returns false and leaves value unchanged.
// A start or level frame must not move a motor unless both fields parse.
bool readJsonInt(const char* json, const char* key, int& value) {
  const char* p = strstr(json, key);
  if (!p) return false;
  p += strlen(key);
  while (*p == ' ' || *p == ':') p++;
  if (!isdigit(static_cast<unsigned char>(*p))) return false;
  int v = 0;
  while (isdigit(static_cast<unsigned char>(*p))) {
    v = v * 10 + (*p - '0');
    if (v > 100) return false;
    p++;
  }
  value = v;
  return true;
}

// Duty register 0..4095 shown as a whole percent. Integer division means a
// commanded 1% (duty 40) still displays as 0. This is a readout, not a
// value that is written back into the command.
int appliedPercent(uint16_t duty) {
  return (int)((uint32_t)duty * 100 / KMaxDuty);
}

// One status object for the owner and for any view-only page.
// a/b are commanded percents. au/al are the duties on the pins right now,
// which trail a/b while soft start is stepping. du/dl are the raw 12-bit duties.
void fillStatus(char* buf, size_t size) {
  const char* state = !motors.ready() ? "error" : (running ? "running" : "stopped");
  snprintf(buf, size,
           "{\"t\":\"status\",\"state\":\"%s\",\"running\":%s,\"a\":%d,\"b\":%d,"
           "\"au\":%d,\"al\":%d,\"du\":%u,\"dl\":%u,\"pwm\":%s,\"ctrl\":%d,\"up\":%lu}",
           state,
           running ? "true" : "false",
           userUpper,
           userLower,
           appliedPercent(motors.getUpperDuty()),
           appliedPercent(motors.getLowerDuty()),
           motors.getUpperDuty(),
           motors.getLowerDuty(),
           motors.ready() ? "true" : "false",
           controller,
           millis());
}

void sendStatus(uint8_t num) {
  char buf[240];
  fillStatus(buf, sizeof(buf));
  ws.sendTXT(num, buf);
}

void broadcastStatus() {
  char buf[240];
  fillStatus(buf, sizeof(buf));
  ws.broadcastTXT(buf);
  lastStatusBroadcast = millis();
}

// HTTP status for a tool that does not speak the WebSocket protocol.
void sendJson() {
  if (!bootBannerPrinted) {
    bootBannerPrinted = true;
    printBootBanner();
  }
  server.sendHeader("Cache-Control", "no-store");
  String body = "{\"connected\":true,\"state\":\"";
  body += !motors.ready() ? "error" : (running ? "running" : "stopped");
  body += "\",\"running\":";
  body += running ? "true" : "false";
  body += ",\"motor1\":" + String(userUpper);
  body += ",\"motor2\":" + String(userLower);
  body += ",\"applied1\":" + String(appliedPercent(motors.getUpperDuty()));
  body += ",\"applied2\":" + String(appliedPercent(motors.getLowerDuty()));
  body += ",\"uptime_ms\":" + String(millis());
  body += ",\"outputs_enabled\":";
  body += motors.ready() ? "true" : "false";
  body += "}";
  server.send(200, "application/json", body);
}

// A live WebSocket owner blocks HTTP start and HTTP speed changes.
// HTTP /api/stop does not call this, so a second tool can still halt the wheels.
bool httpBlocked() {
  return controller >= 0;
}

// Start at the stored targets. If the query carries speeds, motor1 and
// motor2 are both required. One without the other is rejected.
void onStart() {
  if (!motors.ready()) { server.send(409, "text/plain", "PWM unavailable"); return; }
  if (httpBlocked()) { server.send(409, "text/plain", "WebSocket session owns control"); return; }
  if (server.hasArg("motor1") || server.hasArg("motor2")) {
    if (!server.hasArg("motor1") || !server.hasArg("motor2")) {
      server.send(400, "text/plain", "Invalid target"); return;
    }
  }
  running = true;
  lastCommand = millis();
  motors.setSpeeds(userUpper, userLower);
  Serial.println("HTTP START");
  sendJson();
}

// Query values are digit strings only: "0".."100", no sign and no spaces.
bool validPercentText(const String& s) {
  if (s.isEmpty() || s.length() > 3) return false;
  for (size_t i = 0; i < s.length(); ++i) if (!isDigit(s[i])) return false;
  return s.toInt() <= 100;
}

// Store new targets. The pins move only when a run is already in progress.
void onMotors() {
  if (httpBlocked()) { server.send(409, "text/plain", "WebSocket session owns control"); return; }
  if (!server.hasArg("motor1") || !server.hasArg("motor2")) {
    server.send(400, "text/plain", "Missing values"); return;
  }
  const String aText = server.arg("motor1");
  const String bText = server.arg("motor2");
  if (!validPercentText(aText) || !validPercentText(bText)) {
    server.send(400, "text/plain", "Invalid target"); return;
  }
  userUpper = aText.toInt();
  userLower = bText.toInt();
  lastCommand = millis();
  if (running) motors.setSpeeds(userUpper, userLower);
  sendJson();
}

String mimeType(const String& path) {
  if (path.endsWith(".html")) return "text/html";
  if (path.endsWith(".js")) return "application/javascript";
  if (path.endsWith(".css")) return "text/css";
  if (path.endsWith(".svg")) return "image/svg+xml";
  if (path.endsWith(".png")) return "image/png";
  if (path.endsWith(".webmanifest")) return "application/manifest+json";
  if (path.endsWith(".json")) return "application/json";
  return "application/octet-stream";
}

void sendFile(File& file, const String& type) {
  server.sendHeader("Cache-Control", "no-store");
  server.streamFile(file, type);
  file.close();
}

// Reject ".." and anything under /api/. Extensionless paths fall back to
// index.html so a client-side route still loads. If the filesystem image
// has not been uploaded, "/" still answers, which separates a bare firmware
// flash from a board that is not on the network.
void serveStatic() {
  String path = server.uri();
  if (path.indexOf("..") >= 0 || path.startsWith("/api/")) {
    server.send(404, "text/plain", "Not found"); return;
  }
  if (path == "/") path = "/index.html";
  if (LittleFS.exists(path)) {
    File file = LittleFS.open(path, "r");
    sendFile(file, mimeType(path));
  } else if (LittleFS.exists("/index.html") && path.indexOf('.') < 0) {
    File file = LittleFS.open("/index.html", "r");
    sendFile(file, "text/html");
  } else if (path == "/index.html") {
    server.send(200, "text/html", "<h1>KK3</h1><p>API ready. Upload the React build to LittleFS.</p>");
  } else {
    Serial.print("HTTP 404 ");
    Serial.println(server.uri());
    server.send(404, "text/plain", "Not found");
  }
}

// Registered last, after every /api route. WebServer walks handlers in
// order and stops at the first canHandle() that returns true, so this
// catch-all must stay below the API routes. It claims the request so the
// core does not log "request handler not found" for a normal page load.
class PageHandler : public RequestHandler {
 public:
  bool canHandle(HTTPMethod, String) override { return true; }
  bool handle(WebServer&, HTTPMethod, String) override {
    serveStatic();
    return true;
  }
};

// Remember the commanded percents. setSpeeds() only moves the ramp target.
// MotorController::update(), called from loop(), steps the pin duty.
void applyOwnedTargets(int upper, int lower) {
  userUpper = upper;
  userLower = lower;
  if (running) motors.setSpeeds(userUpper, userLower);
}

// Only the owning client is accepted. STOP is handled before any other
// field in the same packet, so a combined frame cannot start the wheels.
// start may omit both speeds and reuse the stored targets, but it must
// not carry just one of them. level requires both. Anything else is
// ignored and leaves the pins as they are.
void handleWsText(uint8_t num, const char* body) {
  if ((int)num != controller) {
    ws.sendTXT(num, "{\"t\":\"reject\",\"reason\":\"busy\"}");
    return;
  }
  // STOP wins over every other field in the same packet.
  if (hasType(body, "stop")) {
    stopOutputs();
    lastCommand = millis();
    Serial.println("STOP");
    broadcastStatus();
    return;
  }
  if (hasType(body, "hb")) {
    lastCommand = millis();
    return;
  }
  if (hasType(body, "start")) {
    if (!motors.ready()) {
      broadcastStatus();
      return;
    }
    int a = 0;
    int b = 0;
    const bool hasA = readJsonInt(body, "\"a\"", a);
    const bool hasB = readJsonInt(body, "\"b\"", b);
    if (hasA != hasB) return;
    if (hasA) applyOwnedTargets(a, b);
    running = true;
    lastCommand = millis();
    motors.setSpeeds(userUpper, userLower);
    Serial.println("START");
    broadcastStatus();
    return;
  }
  if (!hasType(body, "level")) return;
  int a = 0;
  int b = 0;
  if (!readJsonInt(body, "\"a\"", a) || !readJsonInt(body, "\"b\"", b)) return;
  lastCommand = millis();
  applyOwnedTargets(a, b);
}

void onWsEvent(uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
  switch (type) {
    case WStype_CONNECTED:
      // The first client becomes the owner. A later client still receives
      // hello (ctrl points at that owner) and one status snapshot.
      if (controller < 0) controller = num;
      if (!bootBannerPrinted) {
        bootBannerPrinted = true;
        printBootBanner();
      }
      {
        char hello[48];
        snprintf(hello, sizeof(hello), "{\"t\":\"hello\",\"id\":%u,\"ctrl\":%d}", num, controller);
        ws.sendTXT(num, hello);
      }
      sendStatus(num);
      break;
    case WStype_DISCONNECTED:
      // Losing the owner stops the wheels now. The next connection does
      // not resume the previous run; the operator must press start again.
      if ((int)num == controller) {
        controller = -1;
        stopOutputs();
        Serial.println("WS DISCONNECT: STOP");
        broadcastStatus();
      }
      break;
    case WStype_TEXT: {
      // Frames are small fixed JSON. Longer input is cut off rather than
      // allocated. A truncated frame fails the field checks and changes nothing.
      char tmp[128];
      const size_t n = length < sizeof(tmp) - 1 ? length : sizeof(tmp) - 1;
      memcpy(tmp, payload, n);
      tmp[n] = 0;
      handleWsText(num, tmp);
      break;
    }
    default:
      break;
  }
}

void setup() {
  Serial.begin(115200);
  // Native USB CDC can enumerate after the CPU has started. Wait briefly
  // for a monitor, then continue. A missing cable must not hold the motors.
  const unsigned long serialWait = millis();
  while (!Serial && millis() - serialWait < 8000) delay(10);
  if (!motors.begin()) Serial.println("PWM init failed");
  stopOutputs();
  // true: format the partition when the mount fails, so a blank flash can still boot.
  if (!LittleFS.begin(true)) Serial.println("LittleFS mount failed");
  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(AP_SSID, AP_PASSWORD)) {
    // Outputs are already low. Stay here rather than serve a page that looks ready.
    Serial.println("WiFi AP failed");
    while (true) delay(500);
  }
  server.on("/api/status", HTTP_GET, sendJson);
  server.on("/api/start", HTTP_POST, onStart);
  server.on("/api/motors", HTTP_POST, onMotors);
  server.on("/api/stop", HTTP_POST, []() {
    stopOutputs();
    lastCommand = millis();
    Serial.println("HTTP STOP");
    sendJson();
  });
  static PageHandler pages;
  server.addHandler(&pages);
  server.begin();
  ws.begin();
  ws.onEvent(onWsEvent);
  printBootBanner();
  bootBannerPrinted = true;
}

void printBootBanner() {
  Serial.print("SSID=");
  Serial.print(AP_SSID);
  Serial.print(" IP=");
  Serial.print(WiFi.softAPIP());
  Serial.print(" pwm=");
  Serial.print(motors.ready() ? "ready" : "failed");
  Serial.print(" hb_ms=");
  Serial.print(HEARTBEAT_INTERVAL_MS);
  Serial.print(" timeout_ms=");
  Serial.println(CONTROL_TIMEOUT_MS);
}

void loop() {
  server.handleClient();
  ws.loop();
  motors.update();
  // The owning page heartbeats every 500 ms. If none land for two seconds
  // while the wheels are running, treat the phone as gone.
  if (running && millis() - lastCommand > CONTROL_TIMEOUT_MS) {
    stopOutputs();
    Serial.println("SAFETY TIMEOUT: STOP");
    broadcastStatus();
  }
  // Periodic status lets a view-only page follow the soft-start ramp
  // while the sliders are idle.
  if (millis() - lastStatusBroadcast > 1000) broadcastStatus();
  delay(2); // Let the Wi-Fi stack run. The ramp itself is timed by millis().
}
