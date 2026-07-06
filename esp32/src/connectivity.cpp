// ============================================================================
//  connectivity.cpp -- HTTP simple al Convex + servidor HTTP local
// ============================================================================

#include "connectivity.h"
#include "secrets.h"
#include "schedules_store.h"
#include "device_logs.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <ArduinoJson.h>

namespace {
    bool     backendEverOk = false;
    uint32_t lastBackendOk = 0;
    int      lastHttpCode  = 0;

    bool httpPost(const char* path, const String& body, const char* tag) {
        if (WiFi.status() != WL_CONNECTED) {
            logAdd(LOG_WARN, "POST sin wifi", path);
            return false;
        }
        // Log request
        char logMsg[64];
        snprintf(logMsg, sizeof(logMsg), "POST %s (%dB)", path, body.length());
        logAdd(LOG_REQUEST, logMsg, tag);

        HTTPClient http;
        String url = String(CONVEX_URL) + path;
        http.begin(url);
        http.addHeader("Content-Type", "application/json");
        if (strlen(CONVEX_API_KEY) > 0) {
            http.addHeader("Authorization", String("Bearer ") + CONVEX_API_KEY);
        }
        http.setTimeout(HTTP_TIMEOUT_MS);
        int code = http.POST(body);
        http.end();
        lastHttpCode = code;
        if (code == 200 || code == 201) {
            backendEverOk = true;
            lastBackendOk = millis();
            char resp[16];
            snprintf(resp, sizeof(resp), "%d", code);
            logAdd(LOG_RESPONSE, logMsg, resp);
            return true;
        }
        char err[32];
        snprintf(err, sizeof(err), "%s code=%d", tag, code);
        logAdd(LOG_ERROR, "POST fallo", err);
        return false;
    }

    bool httpGet(const char* path, String& resp_out, const char* tag) {
        if (WiFi.status() != WL_CONNECTED) {
            logAdd(LOG_WARN, "GET sin wifi", path);
            return false;
        }
        char logMsg[64];
        snprintf(logMsg, sizeof(logMsg), "GET %s", path);
        logAdd(LOG_REQUEST, logMsg, tag);

        HTTPClient http;
        String url = String(CONVEX_URL) + path;
        http.begin(url);
        if (strlen(CONVEX_API_KEY) > 0) {
            http.addHeader("Authorization", String("Bearer ") + CONVEX_API_KEY);
        }
        http.setTimeout(HTTP_TIMEOUT_MS);
        int code = http.GET();
        resp_out = (code > 0) ? http.getString() : "";
        http.end();
        lastHttpCode = code;
        if (code == 200) {
            backendEverOk = true;
            lastBackendOk = millis();
            char resp[16];
            snprintf(resp, sizeof(resp), "200 (%dB)", resp_out.length());
            logAdd(LOG_RESPONSE, logMsg, resp);
            return true;
        }
        char err[32];
        snprintf(err, sizeof(err), "%s code=%d", tag, code);
        logAdd(LOG_ERROR, "GET fallo", err);
        return false;
    }
}

void connectivitySetup() {
    Serial.printf("[WiFi] conectando a '%s'...\n", WIFI_SSID);
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    uint8_t tries = 0;
    while (WiFi.status() != WL_CONNECTED && tries < 60) {
        delay(500);
        Serial.print(".");
        tries++;
        if (tries % 10 == 0) {
            Serial.printf(" (%d s)\n", tries / 2);
        }
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("[WiFi] OK - IP=%s RSSI=%d dBm\n",
                      WiFi.localIP().toString().c_str(), (int)WiFi.RSSI());
        logAdd(LOG_INFO, "WiFi conectado", WiFi.localIP().toString().c_str());
    } else {
        Serial.println("[WiFi] FAIL - sigue sin conexion");
        logAdd(LOG_ERROR, "WiFi FAIL", WIFI_SSID);
    }
}

bool postTelemetry(
    float moi, float temp, float hum,
    int   hour, int month,
    int   signal, const char* source,
    const char* timestamp,
    const char* dev_id, const char* fw
) {
    StaticJsonDocument<512> doc;
    doc["node_id"]         = dev_id;
    doc["soil_moisture"]   = moi;
    doc["air_temperature"] = temp;
    doc["air_humidity"]    = hum;
    doc["hour_of_day"]     = hour;
    doc["month"]           = month;
    doc["valve_decision"]  = signal;
    doc["source"]          = source;
    doc["timestamp"]       = timestamp;
    doc["firmware"]        = fw;

    String body;
    serializeJson(doc, body);
    return httpPost("/telemetry", body, "telemetry");
}

bool postHeartbeat(
    const char* dev_id, const char* fw,
    int valve, unsigned long uptime_s
) {
    StaticJsonDocument<256> doc;
    doc["node_id"]     = dev_id;
    doc["source"]      = "heartbeat";
    doc["firmware"]    = fw;
    doc["valve_state"] = valve;
    doc["uptime_s"]    = uptime_s;
    String body;
    serializeJson(doc, body);
    return httpPost("/heartbeat", body, "heartbeat");
}

bool getCommands(
    int& out_signal, bool& out_active,
    char* out_source, size_t source_len
) {
    out_signal = 0;
    out_active = false;
    if (out_source && source_len > 0) out_source[0] = '\0';

    String path = String("/commands?node_id=") + NODE_ID;
    String resp;
    if (!httpGet(path.c_str(), resp, "commands")) return false;

    StaticJsonDocument<512> doc;
    if (deserializeJson(doc, resp)) {
        Serial.println("[HTTP] commands: JSON invalido");
        logAdd(LOG_ERROR, "commands JSON invalido", resp.substring(0, 32).c_str());
        return false;
    }

    out_active = doc["active"] | false;
    if (out_active) {
        out_signal = doc["command"] | 0;
    }
    const char* src = doc["source"] | "manual";
    if (out_source && source_len > 0) {
        strncpy(out_source, src, source_len - 1);
        out_source[source_len - 1] = '\0';
    }
    return true;
}

bool isOnline() {
    if (WiFi.status() != WL_CONNECTED) return false;
    if (!backendEverOk) return false;
    return (millis() - lastBackendOk) < 60000;
}

bool isBackendEverOk() {
    return backendEverOk;
}

int getLastHttpCode() {
    return lastHttpCode;
}

// ============================================================================
//  Servidor HTTP local SOLO para debug (ver estado del ESP32)
// ============================================================================
namespace {
    WebServer localServer(80);

    void handleRoot() {
        String html = R"html(
<!DOCTYPE html>
<html><head><title>ESP32 ParqueRiego</title>
<style>body{font-family:system-ui;max-width:600px;margin:30px auto;padding:20px;background:#0a0a0a;color:#fafafa}
h1{color:#22c55e}
.card{background:#1a1a1a;border:1px solid #333;border-radius:8px;padding:16px;margin:12px 0}
button{background:#22c55e;color:#000;border:none;padding:8px 16px;border-radius:4px;cursor:pointer;margin:4px}
pre{background:#000;padding:8px;border-radius:4px;overflow:auto;font-size:11px}
</style></head><body>
<h1>ESP32 - ParqueRiego</h1>
<div class="card">
<p><b>Node:</b> )html" + String(NODE_ID) + R"html(</p>
<p><b>WiFi IP:</b> )html" + WiFi.localIP().toString() + R"html(</p>
<p><b>Backend OK:</b> )html" + (backendEverOk ? "YES" : "NO") + R"html(</p>
<p><b>Schedules (NVS):</b> )html" + String(schedulesCount()) + R"html(</p>
</div>
<div class="card">
<h3>Estado (JSON)</h3>
<pre id="state">Loading...</pre>
</div>
<script>
setInterval(async () => {
  try {
    const r = await fetch('/api/state');
    document.getElementById('state').textContent = await r.text();
  } catch(e) { document.getElementById('state').textContent = e.message; }
}, 2000);
</script>
</body></html>
)html";
        localServer.send(200, "text/html", html);
    }

    void handleState() {
        StaticJsonDocument<256> doc;
        doc["node_id"]     = NODE_ID;
        doc["ip"]          = WiFi.localIP().toString();
        doc["rssi"]        = WiFi.RSSI();
        doc["backend_ok"]  = backendEverOk;
        doc["schedules_nvs"] = schedulesCount();
        doc["logs_pending"] = logsCount();
        String out;
        serializeJson(doc, out);
        localServer.send(200, "application/json", out);
    }
}

void connectivityHttpServerSetup() {
    localServer.on("/", HTTP_GET, handleRoot);
    localServer.on("/api/state", HTTP_GET, handleState);
    localServer.begin();
    Serial.printf("[HTTP local] debug en http://%s\n", WiFi.localIP().toString().c_str());
}

void connectivityHttpServerLoop() {
    localServer.handleClient();
}

// ============================================================================
//  Sincronizacion con Convex (descarga de schedules)
// ============================================================================
bool getSchedulesFromConvex(String& out_json) {
    if (WiFi.status() != WL_CONNECTED) return false;
    HTTPClient http;
    String url = String(CONVEX_URL) + "/schedules?node_id=" + NODE_ID;
    http.begin(url);
    http.setTimeout(HTTP_TIMEOUT_MS);
    int code = http.GET();
    out_json = (code > 0) ? http.getString() : "[]";
    http.end();
    lastHttpCode = code;
    return code == 200;
}

bool postScheduleEvent(uint8_t schedule_id, const char* name, uint16_t duration_sec) {
    if (WiFi.status() != WL_CONNECTED) return false;
    HTTPClient http;
    String url = String(CONVEX_URL) + "/schedule-event";
    http.begin(url);
    http.addHeader("Content-Type", "application/json");
    http.setTimeout(HTTP_TIMEOUT_MS);

    StaticJsonDocument<256> doc;
    doc["node_id"]       = NODE_ID;
    doc["schedule_id"]   = schedule_id;
    doc["schedule_name"] = name;
    doc["duration_sec"]  = duration_sec;
    String body;
    serializeJson(doc, body);

    int code = http.POST(body);
    http.end();
    lastHttpCode = code;
    Serial.printf("[SCH-EVT] report id=%d code=%d\n", schedule_id, code);
    return code == 200;
}

// ============================================================================
//  Device config (modo simulacion, etc)
// ============================================================================
bool getDeviceConfig(DeviceConfig& out) {
    out.ok = false;
    out.simulation_mode = false;
    out.firmware[0] = '\0';
    out.last_seen = 0;
    out.last_heartbeat = 0;

    String path = String("/device-config?node_id=") + NODE_ID;
    String resp;
    if (!httpGet(path.c_str(), resp, "device-config")) return false;

    StaticJsonDocument<256> doc;
    if (deserializeJson(doc, resp)) {
        logAdd(LOG_ERROR, "device-config JSON invalido", "");
        return false;
    }

    out.simulation_mode = doc["simulation_mode"] | false;
    const char* fw = doc["firmware"] | "";
    strncpy(out.firmware, fw, sizeof(out.firmware) - 1);
    out.firmware[sizeof(out.firmware) - 1] = '\0';
    out.last_seen = doc["last_seen"] | 0;
    out.last_heartbeat = doc["last_heartbeat"] | 0;
    out.ok = true;
    return true;
}

bool postDeviceLogs(int max_logs) {
    if (WiFi.status() != WL_CONNECTED) return false;
    if (logsCount() == 0) return true;  // nada que enviar

    // Construir JSON con los ultimos N logs
    DynamicJsonDocument doc(4096);
    JsonArray arr = doc.createNestedArray("logs");
    int n = min((int)logsCount(), (int)max_logs);
    // Enviamos los MAS RECIENTES (los ultimos del buffer)
    int start = (int)logsCount() - n;
    if (start < 0) start = 0;
    for (int i = start; i < (int)logsCount(); i++) {
        LogEntry e;
        if (!logsPeek(i, e)) continue;
        JsonObject obj = arr.createNestedObject();
        obj["node_id"]   = NODE_ID;
        obj["type"]      = logTypeStr(e.type);
        obj["message"]   = e.message;
        obj["data"]      = e.data;
        // Timestamp absoluto (server time - millis ya paso)
        obj["timestamp"] = (uint64_t)(millis() - e.timestamp > 0 ? millis() - e.timestamp : 0);
    }
    String body;
    serializeJson(doc, body);

    if (httpPost("/logs", body, "logs")) {
        logsClear();
        return true;
    }
    return false;
}
