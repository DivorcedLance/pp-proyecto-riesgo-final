// ============================================================================
//  http_task.cpp -- Tarea FreeRTOS en core 0 para HTTP no bloqueante
// ============================================================================

#include "http_task.h"
#include "secrets.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <string.h>

// Debug macros
#define DBG_PRINT(...)    Serial.printf(__VA_ARGS__)
#define DBG_PRINTLN(s)    Serial.println(s)

// --- Estado compartido entre tareas ---
volatile bool     g_overrideActive    = false;
volatile int      g_overrideCommand   = 0;
volatile uint32_t g_lastHttpCode      = 0;
volatile uint32_t g_lastBackendOkMs   = 0;
volatile bool     g_backendEverOk     = false;

// --- Tipos de mensaje en la cola ---
enum MsgType : uint8_t {
    MSG_TELEMETRY,
    MSG_HEARTBEAT,
    MSG_COMMANDS
};

struct HttpMsg {
    MsgType type;
    // Telemetry fields
    float  moi, temp, hum;
    int    hour, month, signal;
    char   source[16];
    char   timestamp[24];
    char   dev_id[32];
    char   fw[24];
    // Heartbeat fields
    int    hb_valve;
    unsigned long hb_uptime;
};

// Cola de mensajes (8 slots)
static QueueHandle_t httpQueue = NULL;

// --- Estado interno de la tarea ---
namespace {
    bool backendEnabled = false;

    bool httpPost(const char* path, const String& body) {
        if (WiFi.status() != WL_CONNECTED) return false;
        if (!backendEnabled) return false;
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
        g_lastHttpCode = code;
        if (code >= 200 && code < 300) {
            g_backendEverOk    = true;
            g_lastBackendOkMs  = millis();
            return true;
        }
        return false;
    }

    bool httpGet(const char* path, String& resp_out) {
        if (WiFi.status() != WL_CONNECTED) return false;
        if (!backendEnabled) return false;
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
        g_lastHttpCode = code;
        if (code == 200) {
            g_backendEverOk   = true;
            g_lastBackendOkMs = millis();
            return true;
        }
        return false;
    }

    void handleTelemetry(const HttpMsg& m) {
        StaticJsonDocument<512> doc;
        doc["node_id"]         = m.dev_id;
        doc["soil_moisture"]   = m.moi;
        doc["air_temperature"] = m.temp;
        doc["air_humidity"]    = m.hum;
        doc["hour_of_day"]     = m.hour;
        doc["month"]           = m.month;
        doc["valve_decision"]  = m.signal;
        doc["source"]          = m.source;
        doc["timestamp"]       = m.timestamp;
        doc["firmware"]        = m.fw;
        String body;
        serializeJson(doc, body);
        httpPost("/telemetry", body);
    }

    void handleHeartbeat(const HttpMsg& m) {
        StaticJsonDocument<256> doc;
        doc["node_id"]    = m.dev_id;
        doc["source"]     = "heartbeat";
        doc["firmware"]   = m.fw;
        doc["valve_state"] = m.hb_valve;
        doc["uptime_s"]   = m.hb_uptime;
        String body;
        serializeJson(doc, body);
        httpPost("/heartbeat", body);
    }

    void handleCommands() {
        String resp;
        if (!httpGet("/commands", resp)) return;
        StaticJsonDocument<512> doc;
        if (deserializeJson(doc, resp)) return;
        g_overrideActive  = doc["active"] | false;
        if (g_overrideActive) {
            g_overrideCommand = doc["command"] | 0;
        }
    }
}

// --- Tarea FreeRTOS (corre en core 0) ---
static void httpTask(void* arg) {
    DBG_PRINTLN("[HTTP task] iniciada en core 0");
    HttpMsg msg;

    for (;;) {
        if (xQueueReceive(httpQueue, &msg, pdMS_TO_TICKS(5000)) == pdTRUE) {
            switch (msg.type) {
                case MSG_TELEMETRY: handleTelemetry(msg); break;
                case MSG_HEARTBEAT:  handleHeartbeat(msg);  break;
                case MSG_COMMANDS:   handleCommands();     break;
            }
        }
        // Imprime solo si hay cambios de estado importantes
        static int prev_code = -1;
        int cur_code = (int)g_lastHttpCode;
        if (cur_code != prev_code) {
            DBG_PRINT("[HTTP] last code=%d backendOk=%d\n", cur_code, g_backendEverOk);
            prev_code = cur_code;
        }
    }
}

void httpTaskStart() {
    // Detectar si hay URL real
    DBG_PRINT("[HTTP task] CONVEX_URL='%s'\n", CONVEX_URL);
    backendEnabled = (strstr(CONVEX_URL, "your-deployment") == NULL);
    if (backendEnabled) {
        DBG_PRINT("[HTTP task] backend habilitado: %s\n", CONVEX_URL);
    } else {
        DBG_PRINTLN("[HTTP task] backend DESHABILITADO (URL placeholder)");
    }

    httpQueue = xQueueCreate(8, sizeof(HttpMsg));
    if (httpQueue == NULL) {
        DBG_PRINTLN("[HTTP task] ERROR creando cola");
        return;
    }
    DBG_PRINTLN("[HTTP task] cola creada");

    BaseType_t res = xTaskCreatePinnedToCore(
        httpTask,           // funcion
        "httpTask",         // nombre
        8192,               // stack size (bytes) - mas que antes para HTTPClient + JSON
        NULL,               // param
        1,                  // prioridad (baja, no afecta al LCD)
        NULL,               // handle
        0                   // core 0
    );
    if (res == pdPASS) {
        DBG_PRINTLN("[HTTP task] tarea creada OK");
    } else {
        DBG_PRINTLN("[HTTP task] ERROR creando tarea");
    }
}

void httpTaskPostTelemetry(
    float moi, float temp, float hum,
    int   hour, int month,
    int   signal, const char* source,
    const char* timestamp,
    const char* dev_id, const char* fw
) {
    if (!backendEnabled) {
        // Sin backend, no hacer nada (silencioso)
        return;
    }
    if (httpQueue == NULL) return;
    HttpMsg m = {};
    m.type    = MSG_TELEMETRY;
    m.moi     = moi;
    m.temp    = temp;
    m.hum     = hum;
    m.hour    = hour;
    m.month   = month;
    m.signal  = signal;
    strncpy(m.source,    source    ? source    : "", sizeof(m.source)    - 1);
    strncpy(m.timestamp, timestamp ? timestamp : "", sizeof(m.timestamp) - 1);
    strncpy(m.dev_id,    dev_id    ? dev_id    : "", sizeof(m.dev_id)    - 1);
    strncpy(m.fw,        fw        ? fw        : "", sizeof(m.fw)        - 1);
    // No bloqueante: si la cola esta llena, descarta (no es grave)
    xQueueSend(httpQueue, &m, 0);
}

void httpTaskPostHeartbeat(
    const char* dev_id, const char* fw,
    int valve, unsigned long uptime_s
) {
    if (!backendEnabled) return;
    if (httpQueue == NULL) return;
    HttpMsg m = {};
    m.type      = MSG_HEARTBEAT;
    m.hb_valve  = valve;
    m.hb_uptime = uptime_s;
    strncpy(m.dev_id, dev_id ? dev_id : "", sizeof(m.dev_id) - 1);
    strncpy(m.fw,     fw     ? fw     : "", sizeof(m.fw)     - 1);
    xQueueSend(httpQueue, &m, 0);
}

void httpTaskRequestCommands() {
    if (!backendEnabled) return;
    if (httpQueue == NULL) return;
    HttpMsg m = {};
    m.type = MSG_COMMANDS;
    xQueueSend(httpQueue, &m, 0);
}

bool httpTaskIsBackendOk() {
    if (!g_backendEverOk) return false;
    return (millis() - g_lastBackendOkMs) < 30000;
}
