/*
 * =============================================================================
 *  sketch.ino  --  Sistema Inteligente de Riego (Edge AI) -- Parques Urbanos
 *  UNMSM FISI -- Practicas Pre-Profesionales -- Grupo 2
 *
 *  Edge AI: Decision Tree Classifier (max_depth=8) en modelo_edge.h
 *  Inferencia 100% offline. La conectividad solo se usa para telemetria
 *  opcional y para recibir overrides manuales.
 *
 *  Wokwi: ESP32 DevKit + DHT22 + potenciometro (simula SEN0193) + rele + LED
 *         + buzzer + LCD 20x4.
 * =============================================================================
 */

#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <DHT.h>
#include <LiquidCrystal.h>
#include "modelo_edge.h"

// =============================================================================
//  DEBUG
// =============================================================================
#define DEBUG_FW 1
#if DEBUG_FW
  #define DBG_PRINT(...)    Serial.printf(__VA_ARGS__)
  #define DBG_PRINTLN(s)    Serial.println(s)
#else
  #define DBG_PRINT(...)    do {} while (0)
  #define DBG_PRINTLN(s)    do {} while (0)
#endif

// =============================================================================
//  CONFIG
// =============================================================================
const char* WIFI_SSID     = "Wokwi-GUEST";
const char* WIFI_PASSWORD = "";

// API_BASE: unico lugar donde se hardcodea la URL del backend.
// build.ps1 reemplaza automaticamente este valor con el contenido
// de `tunnel.txt` justo antes de compilar.
String API_BASE = "https://legal-wombats-shine.loca.lt";

const char* NODE_ID          = "ESP32_PARQUE_01";
const char* FIRMWARE_VERSION = "wokwi-dt8-edge-primary";

constexpr uint8_t  PIN_DHT       = 4;
constexpr uint8_t  PIN_MOI_POT   = 34;
constexpr uint8_t  PIN_RELAY     = 26;
constexpr uint8_t  PIN_BUZZER    = 25;

constexpr uint8_t  PIN_LCD_RS    = 16;
constexpr uint8_t  PIN_LCD_E     = 17;
constexpr uint8_t  PIN_LCD_D4    = 18;
constexpr uint8_t  PIN_LCD_D5    = 19;
constexpr uint8_t  PIN_LCD_D6    = 21;
constexpr uint8_t  PIN_LCD_D7    = 22;

// Periodos (ms)
constexpr uint16_t SENSOR_PERIOD_MS   = 5000;     // ciclo principal de sensado
constexpr uint32_t HEARTBEAT_MS       = 30000;
constexpr uint32_t OVERRIDE_POLL_MS   = 3000;     // cada cuanto consulta el override
constexpr uint32_t WIFI_RETRY_MS      = 15000;    // intento de reconexion WiFi
constexpr uint16_t HTTP_TIMEOUT_MS   = 6000;     // timeout HTTP (loca.lt es lento)
constexpr uint8_t  HTTP_RETRIES      = 2;        // reintentos antes de rendirse

// Validacion basica del node_id (solo letras, numeros, _ y -).
// Si NODE_ID tiene caracteres raros, el backend lo rechaza.
#define NODE_ID_VALID(c) (((c) >= 'A' && (c) <= 'Z') || \
                          ((c) >= 'a' && (c) <= 'z') || \
                          ((c) >= '0' && (c) <= '9') || \
                          (c) == '_' || (c) == '-')

// =============================================================================
//  ESTADO
// =============================================================================
DHT dht(PIN_DHT, DHT22);
LiquidCrystal lcd(PIN_LCD_RS, PIN_LCD_E, PIN_LCD_D4, PIN_LCD_D5, PIN_LCD_D6, PIN_LCD_D7);

static int      lastValveSignal    = 0;
static float    lastSoil           = 0.0f;
static float    lastTemp           = 0.0f;
static float    lastHum            = 0.0f;
static int      lastEdgeSignal     = 0;
static bool     cloudOverrideEnabled = false;
static int      cloudOverrideSignal  = 0;
static const char* cloudOverrideSource = "edge";
static uint32_t lastOverridePollMs    = 0;
static uint32_t lastSensorMs          = 0;
static uint32_t lastHeartbeat         = 0;
static uint32_t bootMs                = 0;
static bool     backendEverOk         = false;
static uint32_t lastBackendOkMs       = 0;

// LCD cache (evita parpadeo)
static char lcdLast[4][21] = {"", "", "", ""};

// Ultimo HTTP code recibido del backend (para debug en LCD)
static int  lastHttpCode  = 0;

// =============================================================================
//  CONEXION / ESTADO BACKEND
// =============================================================================
bool backendAvailable() {
  if (WiFi.status() != WL_CONNECTED) return false;
  return true;
}

void noteBackendResult(bool ok) {
  if (ok) {
    backendEverOk  = true;
    lastBackendOkMs = millis();
  }
}

// =============================================================================
//  LCD HELPERS
// =============================================================================
void lcdWriteLine(int row, const char* txt) {
  if (strncmp(lcdLast[row], txt, 20) == 0) return;  // sin cambio
  strncpy(lcdLast[row], txt, 20);
  lcdLast[row][20] = '\0';
  lcd.setCursor(0, row);
  lcd.print(txt);
  for (int i = strlen(txt); i < 20; i++) lcd.print(' ');
}

void lcdInit() {
  lcd.begin(20, 4);
  lcd.clear();
  for (int i = 0; i < 4; i++) lcdLast[i][0] = '\0';
}

void lcdRenderLive() {
  // Fila 1: lectura + indicador de conexion
  bool online = backendEverOk && ((int32_t)(millis() - lastBackendOkMs) < 30000);
  char linkChar = online ? '*' : '.';
  char l1[21];
  snprintf(l1, sizeof(l1), "MOI:%2.0f%% T:%2.0fC H:%2.0f%%%c",
           lastSoil, lastTemp, lastHum, linkChar);
  lcdWriteLine(0, l1);

  // Fila 2: estado del rele
  char l2[21];
  snprintf(l2, sizeof(l2), "RELE: %s", lastValveSignal ? "ON " : "OFF");
  lcdWriteLine(1, l2);

  // Fila 3: fuente de la decision
  char l3[21];
  if (cloudOverrideEnabled) {
    snprintf(l3, sizeof(l3), "OVERRIDE:%s", cloudOverrideSignal ? "ON " : "OFF");
  } else {
    snprintf(l3, sizeof(l3), "SOURCE %-9s", cloudOverrideSource);
  }
  lcdWriteLine(2, l3);

  // Fila 4: decision del edge AI + estado HTTP
  char l4[21];
  snprintf(l4, sizeof(l4), "AI:%s HTTP:%3d     ",
           lastEdgeSignal ? "ON" : "OFF",
           lastHttpCode);
  lcdWriteLine(3, l4);
}

// =============================================================================
//  LECTURAS
// =============================================================================
float lastValidTemp = NAN;
float lastValidHum  = NAN;

String makeTimestamp() {
  unsigned long ms = (millis() - bootMs) / 1000;
  unsigned long d  = ms / 86400UL;
  unsigned long h  = (ms / 3600UL) % 24UL;
  unsigned long m  = (ms / 60UL)   % 60UL;
  unsigned long s  = ms % 60UL;
  char buf[24];
  snprintf(buf, sizeof(buf), "1970-01-%02luT%02lu:%02lu:%02luZ", d + 1, h, m, s);
  return String(buf);
}

bool readDhtRobust(float& outTemp, float& outHum) {
  outTemp = NAN;
  outHum  = NAN;
  for (int i = 0; i < 5; i++) {
    float t = dht.readTemperature();
    float h = dht.readHumidity();
    if (!isnan(t) && !isnan(h)) {
      outTemp = t;
      outHum  = h;
      lastValidTemp = t;
      lastValidHum  = h;
      return true;
    }
    delay(250);
  }
  return false;
}

float readMoiPercent() {
  int raw = analogRead(PIN_MOI_POT);
  float pct = (raw / 4095.0f) * 100.0f;
  if (pct < 0)   pct = 0;
  if (pct > 100) pct = 100;
  return pct;
}

void applyActuator(int signal) {
  if (signal == lastValveSignal) return;
  if (signal == 1) {
    digitalWrite(PIN_RELAY, LOW);  // active low
    tone(PIN_BUZZER, 2000, 120);
    DBG_PRINTLN("[ACT] Rele ON");
  } else {
    digitalWrite(PIN_RELAY, HIGH);
    DBG_PRINTLN("[ACT] Rele OFF");
  }
  lastValveSignal = signal;
}

// =============================================================================
//  HTTP HELPERS
// =============================================================================

// POST con reintentos. Devuelve true si el servidor respondio 200/201.
static bool httpPostWithRetry(const char* path, const String& body, const char* tag) {
  for (uint8_t attempt = 1; attempt <= HTTP_RETRIES; ++attempt) {
    if (!backendAvailable()) {
      DBG_PRINT("[HTTP] %s attempt %d: sin WiFi, saltando\n", tag, attempt);
      return false;
    }
    HTTPClient http;
    String url = API_BASE + path;
    http.begin(url);
    http.addHeader("Content-Type", "application/json");
    http.addHeader("bypass-tunnel-reminder", "1");
    http.setTimeout(HTTP_TIMEOUT_MS);
    int code = http.POST(body);
    String resp = (code > 0) ? http.getString() : "";
    http.end();
    lastHttpCode = code;
    if (code == 200 || code == 201) {
      if (attempt > 1) DBG_PRINT("[HTTP] %s OK en attempt %d (code=%d)\n", tag, attempt, code);
      return true;
    }
    DBG_PRINT("[HTTP] %s attempt %d/%d -> code=%d",
              tag, attempt, HTTP_RETRIES, code);
    if (!resp.isEmpty()) DBG_PRINT(" body=%s", resp.substring(0, 100).c_str());
    DBG_PRINTLN("");
    if (attempt < HTTP_RETRIES) delay(500);
  }
  return false;
}

bool postTelemetry(float moi, float temp, float hum, int signal, const char* source) {
  if (!backendAvailable()) {
    DBG_PRINTLN("[HTTP] skip: sin WiFi");
    return false;
  }

  StaticJsonDocument<384> doc;
  doc["soil_moisture"]   = moi;
  doc["air_temperature"] = temp;
  doc["air_humidity"]    = hum;
  doc["valve_decision"]  = signal;
  doc["node_id"]         = NODE_ID;
  doc["source"]          = source;
  doc["timestamp"]       = makeTimestamp();

  String body;
  serializeJson(doc, body);

  bool ok = httpPostWithRetry("/api/iot/telemetry", body, "telemetry");
  noteBackendResult(ok);
  if (!ok) {
    DBG_PRINTLN("[HTTP] POST telemetry FALLO -- revisa connectivity / API_BASE / tunnel");
  }
  return ok;
}

bool pollCloudOverride() {
  if (!backendAvailable()) return false;
  HTTPClient http;
  String url = API_BASE + "/api/iot/status";
  http.begin(url);
  http.addHeader("bypass-tunnel-reminder", "1");
  http.setTimeout(HTTP_TIMEOUT_MS);
  int code = http.GET();
  String resp = (code > 0) ? http.getString() : "";
  http.end();
  lastHttpCode = code;
  noteBackendResult(code == 200);
  if (code != 200) {
    DBG_PRINT("[HTTP] GET /api/iot/status -> %d\n", code);
    return false;
  }

  StaticJsonDocument<384> doc;
  if (deserializeJson(doc, resp)) return false;

  JsonVariant ovr = doc["active_override"];
  if (ovr.isNull()) {
    cloudOverrideEnabled = false;
    cloudOverrideSignal  = 0;
    cloudOverrideSource  = "edge";
    return true;
  }
  bool active = ovr["active"] | false;
  int  cmd    = ovr["command"] | -1;
  if (active && (cmd == 0 || cmd == 1)) {
    cloudOverrideEnabled = true;
    cloudOverrideSignal  = cmd;
    cloudOverrideSource  = ovr["source"] | "manual";
  } else {
    cloudOverrideEnabled = false;
    cloudOverrideSignal  = 0;
    cloudOverrideSource  = "edge";
  }
  return true;
}

bool postHeartbeat() {
  // Heartbeat reutiliza el endpoint de telemetría con source="heartbeat"
  // y los ultimos valores cacheados.
  if (!backendAvailable()) return false;
  StaticJsonDocument<384> doc;
  doc["node_id"]         = NODE_ID;
  doc["source"]          = "heartbeat";
  doc["timestamp"]       = makeTimestamp();
  doc["soil_moisture"]   = lastSoil;
  doc["air_temperature"] = lastTemp;
  doc["air_humidity"]    = lastHum;
  doc["valve_decision"]  = lastValveSignal;
  doc["firmware"]        = FIRMWARE_VERSION;
  doc["uptime_s"]        = (millis() - bootMs) / 1000;
  String body;
  serializeJson(doc, body);
  bool ok = httpPostWithRetry("/api/iot/telemetry", body, "heartbeat");
  return ok;
}

// =============================================================================
//  CONEXION WIFI
// =============================================================================
static uint32_t lastWifiRetryMs = 0;

void connectWifi() {
  lcdWriteLine(0, "Conectando WiFi...");
  lcdWriteLine(1, WIFI_SSID);
  DBG_PRINTLN("[WiFi] iniciando STA...");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  uint8_t tries = 0;
  while (WiFi.status() != WL_CONNECTED && tries < 40) {
    delay(250);
    tries++;
  }
  if (WiFi.status() == WL_CONNECTED) {
    DBG_PRINT("[WiFi] conectado, IP=%s RSSI=%d\n",
              WiFi.localIP().toString().c_str(), (int)WiFi.RSSI());
    char l1[21], l2[21];
    snprintf(l1, sizeof(l1), "WiFi OK");
    snprintf(l2, sizeof(l2), "%s", WiFi.localIP().toString().c_str());
    lcdWriteLine(0, l1);
    lcdWriteLine(1, l2);
  } else {
    DBG_PRINT("[WiFi] NO conectado (status=%d)\n", (int)WiFi.status());
    lcdWriteLine(0, "WiFi FAIL");
    lcdWriteLine(1, "modo offline");
  }
}

// Llamar periodicamente desde loop() para mantener el WiFi vivo.
// Si la conexion se cae, intenta reconectar sin bloquear el ciclo de sensado.
void wifiWatchdog(uint32_t now) {
  if (WiFi.status() == WL_CONNECTED) return;
  if (now - lastWifiRetryMs < WIFI_RETRY_MS) return;
  lastWifiRetryMs = now;
  DBG_PRINTLN("[WiFi] reconectando...");
  WiFi.reconnect();
}

// =============================================================================
//  SETUP
// =============================================================================
void setup() {
  Serial.begin(115200);
  delay(2000);
  bootMs = millis();

  Serial.println();
  Serial.println("=== WOKWI FIRMWARE (DT-8 Edge AI) ===");

  DBG_PRINTLN("");
  DBG_PRINTLN("==================================================");
  DBG_PRINTLN(" Sistema Inteligente de Riego -- BOOT (DT-8)");
  DBG_PRINTLN("==================================================");
  DBG_PRINT(" ESP32 SDK     : %s\n", ESP.getSdkVersion());
  DBG_PRINT(" Firmware ver  : %s\n", FIRMWARE_VERSION);
  DBG_PRINT(" Edge AI       : Decision Tree max_depth=8\n");
  DBG_PRINT(" API_BASE      : %s\n", API_BASE.c_str());
  DBG_PRINTLN("--------------------------------------------------");

  pinMode(PIN_RELAY,  OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_RELAY, HIGH);  // rele apagado (active low)
  DBG_PRINTLN("[OK] pinMode + relay HIGH (off)");

  dht.begin();
  delay(2000);
  DBG_PRINTLN("[OK] dht.begin() + 2s warm-up");

  // Self-test del edge AI
  int test1 = predict(25.0f, 25.0f, 12.0f);
  int test2 = predict(70.0f, 22.0f, 12.0f);
  int test3 = predict(45.0f, 28.0f, 14.0f);
  DBG_PRINT("[SELFTEST] seco(moi=25,T=25,t=12) -> %d\n", test1);
  DBG_PRINT("[SELFTEST] optimo(moi=70,T=22,t=12) -> %d\n", test2);
  DBG_PRINT("[SELFTEST] medio(moi=45,T=28,t=14) -> %d\n", test3);
  DBG_PRINTLN("[OK] predict() self-test completado");

  lcdInit();
  lcdWriteLine(0, "Sistema de Riego");
  lcdWriteLine(1, "DT-8 boot...");
  lcdWriteLine(2, "");
  lcdWriteLine(3, "");

  connectWifi();
  DBG_PRINTLN("[OK] setup() completo. Entrando a loop().");
}

// =============================================================================
//  LOOP
// =============================================================================
void loop() {
  unsigned long now = millis();

  // === 0) Watchdog WiFi: reconectar si se cayo ===
  wifiWatchdog(now);

  // === 1) Polling del override desde la nube ===
  if (now - lastOverridePollMs >= OVERRIDE_POLL_MS) {
    lastOverridePollMs = now;
    if (backendAvailable()) pollCloudOverride();
  }

  // === 2) Ciclo de sensor + edge AI ===
  if (now - lastSensorMs >= SENSOR_PERIOD_MS) {
    lastSensorMs = now;
    float t   = NAN, h = NAN;
    bool  dhtOk = readDhtRobust(t, h);
    float moi = readMoiPercent();

    if (!dhtOk) {
      if (!isnan(lastValidTemp) && !isnan(lastValidHum)) {
        t = lastValidTemp;
        h = lastValidHum;
      } else {
        DBG_PRINTLN("[DHT] sin lectura valida, saltando");
        return;
      }
    }

    // Hora simulada desde el boot (suficiente para el modelo)
    float time_h = (float)(((now / 1000UL) / 3600UL) % 24UL);

    DBG_PRINT("[loop] DHT t=%.1f h=%.1f moi=%.1f t=%.0fh\n",
              t, h, moi, time_h);

    // 2.1) Edge AI: inferencia LOCAL con el DT(8)
    int edgeSignal = predict(moi, t, time_h);
    lastSoil      = moi;
    lastTemp      = t;
    lastHum       = h;
    lastEdgeSignal = edgeSignal;

    DBG_PRINT("[EDGE] predict(moi=%.1f, T=%.1f, t=%.0f) -> %d (%s)\n",
              moi, t, time_h, edgeSignal, edgeSignal ? "REGAR" : "NO REGAR");

    // 2.2) Override de la nube (si esta activo)
    int target = edgeSignal;
    if (cloudOverrideEnabled) {
      target = cloudOverrideSignal;
      DBG_PRINT("[OVERRIDE] Forzando signal=%d desde la nube\n", target);
    }
    cloudOverrideSource = cloudOverrideEnabled ? "manual" : "edge";

    // 2.3) Aplicar al rele
    applyActuator(target);

    // 2.4) Reportar al backend
    if (backendAvailable()) {
      const char* src = cloudOverrideEnabled ? "override" : "edge_ai";
      postTelemetry(moi, t, h, target, src);
    }

    // 2.5) Refrescar la LCD
    lcdRenderLive();
  }

  // === 3) Heartbeat ===
  if (now - lastHeartbeat >= HEARTBEAT_MS) {
    lastHeartbeat = now;
    if (backendAvailable()) postHeartbeat();
  }
}
