#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>

// ===== iPhone hotspot =====
const char* WIFI_SSID = "My";
const char* WIFI_PASS = "12345678";

// ===== Pins =====
const uint8_t PIN_PUMP   = D1;
const uint8_t LED_RED    = D5;
const uint8_t LED_GREEN  = D6;
const uint8_t LED_YELLOW = D7;
const uint8_t PIN_BUZZER = D2;

ESP8266WebServer server(80);

// ===== State =====
bool autoMode = true;
bool pumpOn = false;
bool manualMode = false;

int threshold = 40;            // %
int moisturePercent = 0;       // 0..100

// Manual watering timer
unsigned long manualStopAt = 0;

// Buzzer (non-blocking beep)
bool beepActive = false;
unsigned long beepStopAt = 0;

// Sensor calibration (adjust later)
int DRY_RAW = 820;  // raw A0 when dry
int WET_RAW = 360;  // raw A0 when wet

// Smoothing
const uint8_t SMOOTH_N = 10;
int smoothBuf[SMOOTH_N];
uint8_t smoothIdx = 0;
long smoothSum = 0;

// Timing
unsigned long lastSensorRead = 0;

// ================= CORS HELPERS =================
void addCORSHeaders() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "*");
  // optional cache-control for stability
  server.sendHeader("Cache-Control", "no-store");
}

void handleOptions() {
  addCORSHeaders();
  server.send(204); // No Content
}

void sendJson(const String& body) {
  addCORSHeaders();
  server.send(200, "application/json", body);
}

void sendText(const String& body) {
  addCORSHeaders();
  server.send(200, "text/plain", body);
}

// ===== Helpers =====
static inline int clampi(int v, int lo, int hi) { return (v < lo) ? lo : (v > hi) ? hi : v; }

int rawToPercent(int raw) {
  int lo = min(DRY_RAW, WET_RAW);
  int hi = max(DRY_RAW, WET_RAW);
  raw = clampi(raw, lo, hi);

  // typical: dry raw > wet raw
  if (DRY_RAW > WET_RAW) {
    long pct = (long)(hi - raw) * 100L / (hi - lo);
    return clampi((int)pct, 0, 100);
  } else {
    long pct = (long)(raw - lo) * 100L / (hi - lo);
    return clampi((int)pct, 0, 100);
  }
}

void startBeep(unsigned long ms = 120) {
  digitalWrite(PIN_BUZZER, HIGH);
  beepActive = true;
  beepStopAt = millis() + ms;
}

void updateBeep() {
  if (beepActive && (long)(millis() - beepStopAt) >= 0) {
    digitalWrite(PIN_BUZZER, LOW);
    beepActive = false;
  }
}

void applyOutputs(bool pump, bool isManual) {
  pumpOn = pump;
  manualMode = (pump && isManual);

  digitalWrite(PIN_PUMP, pump ? HIGH : LOW);

  if (!pump) {
    digitalWrite(LED_RED, HIGH);
    digitalWrite(LED_GREEN, LOW);
    digitalWrite(LED_YELLOW, LOW);
  } else if (isManual) {
    digitalWrite(LED_RED, LOW);
    digitalWrite(LED_GREEN, LOW);
    digitalWrite(LED_YELLOW, HIGH);
  } else {
    digitalWrite(LED_RED, LOW);
    digitalWrite(LED_GREEN, HIGH);
    digitalWrite(LED_YELLOW, LOW);
  }
}

void stopPump() {
  manualStopAt = 0;
  applyOutputs(false, false);
}

void startManualPump(unsigned long seconds) {
  if (!pumpOn) startBeep(120);
  applyOutputs(true, true);
  manualStopAt = millis() + seconds * 1000UL;
}

void readSensorSmooth() {
  int v = analogRead(A0);

  smoothSum -= smoothBuf[smoothIdx];
  smoothBuf[smoothIdx] = v;
  smoothSum += v;
  smoothIdx = (smoothIdx + 1) % SMOOTH_N;

  int avg = (int)(smoothSum / SMOOTH_N);
  moisturePercent = rawToPercent(avg);
}

String statusJson() {
  // Must match your JS keys
  String s = "{";
  s += "\"moisture\":" + String(moisturePercent) + ",";
  s += "\"autoMode\":" + String(autoMode ? "true" : "false") + ",";
  s += "\"threshold\":" + String(threshold) + ",";
  s += "\"pump\":" + String(pumpOn ? "true" : "false");
  s += "}";
  return s;
}

// ===== API handlers (very light, no delays) =====
void handleStatus() {
  sendJson(statusJson());
}

void handleAuto() {
  if (server.hasArg("enabled")) {
    autoMode = (server.arg("enabled").toInt() == 1);
    if (!autoMode && !manualMode) stopPump();
  }
  sendJson(statusJson());
}

void handleThreshold() {
  if (server.hasArg("value")) {
    threshold = clampi(server.arg("value").toInt(), 0, 100);
  }
  sendJson(statusJson());
}

void handleWater() {
  unsigned long sec = 5;
  if (server.hasArg("seconds")) {
    long v = server.arg("seconds").toInt();
    if (v < 1) v = 1;
    if (v > 600) v = 600;
    sec = (unsigned long)v;
  }
  startManualPump(sec);
  sendJson(statusJson());
}

void setup() {
  Serial.begin(115200);

  pinMode(PIN_PUMP, OUTPUT);
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);

  digitalWrite(PIN_BUZZER, LOW);

  // init smoothing buffer to current readings (avoid weird initial values)
  for (int i = 0; i < SMOOTH_N; i++) {
    smoothBuf[i] = analogRead(A0);
    smoothSum += smoothBuf[i];
  }

  applyOutputs(false, false);

  WiFi.mode(WIFI_STA);
  WiFi.disconnect(true);
  delay(500);

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Connecting");
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
    yield();
  }

  Serial.println("\nConnected!");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());

  // ===== Routes =====
  server.on("/api/status", HTTP_OPTIONS, handleOptions);
  server.on("/api/auto", HTTP_OPTIONS, handleOptions);
  server.on("/api/threshold", HTTP_OPTIONS, handleOptions);
  server.on("/api/water", HTTP_OPTIONS, handleOptions);
  server.on("/", HTTP_OPTIONS, handleOptions);

  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/auto", HTTP_GET, handleAuto);
  server.on("/api/threshold", HTTP_GET, handleThreshold);
  server.on("/api/water", HTTP_GET, handleWater);

  server.on("/", HTTP_GET, []() {
    sendText("Smart Irrigation API OK. Use /api/status");
  });

  // (optional) fallback for any other path
  server.onNotFound([]() {
    addCORSHeaders();
    server.send(404, "text/plain", "Not found");
  });

  server.begin();
  Serial.println("Server started");
}

void loop() {
  // keep wifi happy
  server.handleClient();
  yield();

  // sensor read every 300ms
  if (millis() - lastSensorRead >= 300) {
    lastSensorRead = millis();
    readSensorSmooth();
  }

  // buzzer update
  updateBeep();

  // manual timer end
  if (manualMode && manualStopAt > 0 && (long)(millis() - manualStopAt) >= 0) {
    stopPump();
  }

  // auto logic when not manual
  if (autoMode && !manualMode) {
    const int H = 5; // hysteresis

    if (!pumpOn && moisturePercent < threshold) {
      startBeep(120);
      applyOutputs(true, false); // auto pump => GREEN
    } else if (pumpOn && moisturePercent >= threshold + H) {
      stopPump();
    }
  }
}
