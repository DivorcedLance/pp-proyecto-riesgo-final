// ============================================================================
//  schedules_store.cpp -- Persistencia de schedules en NVS
// ============================================================================

#include "schedules_store.h"
#include <Preferences.h>
#include <ArduinoJson.h>

namespace {
    Preferences prefs;
    const char* NVS_NS = "schedules";
    const char* NVS_KEY = "data";
    const char* NVS_KEY_COUNT = "count";

    // Buffer serializado
    StaticJsonDocument<2048> doc;
    char jsonBuffer[2048];
}

void schedulesSetup() {
    prefs.begin(NVS_NS, false);  // read-write
    Serial.println("[SCH] modulo de schedules inicializado");
    int n = prefs.getInt(NVS_KEY_COUNT, 0);
    Serial.printf("[SCH] %d schedules guardados en NVS\n", n);
}

int schedulesCount() {
    return prefs.getInt(NVS_KEY_COUNT, 0);
}

bool schedulesGet(int idx, Schedule& out) {
    size_t len = prefs.getBytesLength(NVS_KEY);
    if (len == 0) return false;
    prefs.getBytes(NVS_KEY, jsonBuffer, sizeof(jsonBuffer));
    doc.clear();
    if (deserializeJson(doc, jsonBuffer) != DeserializationError::Ok) return false;

    JsonArray arr = doc["schedules"].as<JsonArray>();
    if (idx < 0 || idx >= (int)arr.size()) return false;

    JsonObject obj = arr[idx];
    out.id           = obj["id"] | 0;
    out.enabled      = obj["enabled"] | false;
    strncpy(out.name, obj["name"] | "", SCHEDULE_NAME_LEN);
    out.days_mask    = obj["days"] | 0;
    out.hour         = obj["hour"] | 0;
    out.minute       = obj["minute"] | 0;
    out.duration_sec = obj["duration"] | 0;
    out.last_triggered = obj["last"] | 0;
    return true;
}

bool schedulesGetById(uint8_t id, Schedule& out) {
    for (int i = 0; i < schedulesCount(); i++) {
        Schedule s;
        if (schedulesGet(i, s) && s.id == id) {
            out = s;
            return true;
        }
    }
    return false;
}

// Reconstruye el JSON desde NVS y devuelve
String schedulesToJson() {
    size_t len = prefs.getBytesLength(NVS_KEY);
    if (len == 0) return "{\"schedules\":[]}";
    prefs.getBytes(NVS_KEY, jsonBuffer, sizeof(jsonBuffer));
    return String(jsonBuffer);
}

// Helper: lee el JSON actual
static bool loadDoc(JsonDocument& d) {
    size_t len = prefs.getBytesLength(NVS_KEY);
    if (len == 0) return false;
    prefs.getBytes(NVS_KEY, jsonBuffer, sizeof(jsonBuffer));
    return deserializeJson(d, jsonBuffer) == DeserializationError::Ok;
}

// Helper: guarda el JSON
static void saveDoc(JsonDocument& d) {
    size_t n = serializeJson(d, jsonBuffer, sizeof(jsonBuffer));
    if (n > 0 && n < sizeof(jsonBuffer)) {
        prefs.putBytes(NVS_KEY, jsonBuffer, n + 1);
    }
}

// Helper: encuentra siguiente ID disponible
static uint8_t nextId() {
    int n = schedulesCount();
    for (uint8_t i = 1; i <= 255; i++) {
        bool used = false;
        for (int j = 0; j < n; j++) {
            Schedule s;
            if (schedulesGet(j, s) && s.id == i) { used = true; break; }
        }
        if (!used) return i;
    }
    return 0;
}

bool schedulesAdd(const Schedule& s) {
    if (schedulesCount() >= MAX_SCHEDULES) {
        Serial.println("[SCH] error: maximo de schedules alcanzado");
        return false;
    }
    doc.clear();
    loadDoc(doc);
    JsonArray arr = doc["schedules"].to<JsonArray>();
    if (arr.isNull()) arr = doc.createNestedArray("schedules");

    Schedule ns = s;
    if (ns.id == 0) ns.id = nextId();
    if (ns.name[0] == '\0') snprintf(ns.name, sizeof(ns.name), "Schedule %d", ns.id);

    JsonObject obj = arr.createNestedObject();
    obj["id"]       = ns.id;
    obj["enabled"]  = ns.enabled;
    obj["name"]     = ns.name;
    obj["days"]     = ns.days_mask;
    obj["hour"]     = ns.hour;
    obj["minute"]   = ns.minute;
    obj["duration"] = ns.duration_sec;
    obj["last"]     = 0;

    saveDoc(doc);
    prefs.putInt(NVS_KEY_COUNT, schedulesCount() + 1);

    Serial.printf("[SCH] agregado id=%d '%s' dias=0x%02X %02d:%02d %ds\n",
                  ns.id, ns.name, ns.days_mask, ns.hour, ns.minute, ns.duration_sec);
    return true;
}

bool schedulesUpdate(uint8_t id, const Schedule& s) {
    doc.clear();
    if (!loadDoc(doc)) return false;

    JsonArray arr = doc["schedules"].as<JsonArray>();
    if (arr.isNull()) return false;

    for (JsonObject obj : arr) {
        if ((uint8_t)(obj["id"] | 0) == id) {
            obj["enabled"]  = s.enabled;
            obj["name"]     = s.name;
            obj["days"]     = s.days_mask;
            obj["hour"]     = s.hour;
            obj["minute"]   = s.minute;
            obj["duration"] = s.duration_sec;
            saveDoc(doc);
            Serial.printf("[SCH] actualizado id=%d\n", id);
            return true;
        }
    }
    return false;
}

bool schedulesRemove(uint8_t id) {
    doc.clear();
    if (!loadDoc(doc)) return false;

    JsonArray arr = doc["schedules"].as<JsonArray>();
    if (arr.isNull()) return false;

    bool found = false;
    for (size_t i = 0; i < arr.size(); i++) {
        if ((uint8_t)(arr[i]["id"] | 0) == id) {
            arr.remove(i);
            found = true;
            break;
        }
    }
    if (!found) return false;

    saveDoc(doc);
    prefs.putInt(NVS_KEY_COUNT, schedulesCount() - 1);
    Serial.printf("[SCH] eliminado id=%d\n", id);
    return true;
}

void schedulesClearAll() {
    prefs.clear();
    Serial.println("[SCH] todos los schedules eliminados");
}

bool isDayInMask(uint8_t mask, uint8_t day) {
    if (day > 6) return false;
    return (mask >> day) & 1;
}

bool schedulesTick(uint32_t now_epoch, int& out_idx) {
    // Calcular dia de la semana (0 = domingo) y hora actual
    if (now_epoch < 86400) return false;  // no hay NTP

    struct tm* t = gmtime((time_t*)&now_epoch);
    if (!t) return false;

    uint8_t weekday = t->tm_wday;  // 0=domingo
    uint8_t hour    = t->tm_hour;
    uint8_t minute  = t->tm_min;
    uint8_t second  = t->tm_sec;

    int n = schedulesCount();
    for (int i = 0; i < n; i++) {
        Schedule s;
        if (!schedulesGet(i, s)) continue;
        if (!s.enabled) continue;
        if (!isDayInMask(s.days_mask, weekday)) continue;
        if (s.hour != hour || s.minute != minute) continue;
        // Solo disparar al segundo 0 (una sola vez por minuto)
        if (second != 0) continue;
        // No repetir el mismo dia
        uint32_t day_now = now_epoch / 86400;
        uint32_t day_last = s.last_triggered / 86400;
        if (day_last >= day_now) continue;

        // Marcar como triggered
        doc.clear();
        if (loadDoc(doc)) {
            JsonArray arr = doc["schedules"].as<JsonArray>();
            for (JsonObject obj : arr) {
                if ((uint8_t)(obj["id"] | 0) == s.id) {
                    obj["last"] = now_epoch;
                    saveDoc(doc);
                    break;
                }
            }
        }
        out_idx = i;
        Serial.printf("[SCH] disparado: id=%d '%s' (%ds)\n", s.id, s.name, s.duration_sec);
        return true;
    }
    return false;
}
