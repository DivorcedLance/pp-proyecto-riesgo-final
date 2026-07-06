// ============================================================================
//  device_logs.cpp -- Buffer de logs
// ============================================================================

#include "device_logs.h"
#include <string.h>

namespace {
    LogEntry buffer[LOG_BUFFER_SIZE];
    uint8_t  head = 0;   // siguiente posicion a escribir
    uint8_t  count = 0;  // cantidad de entradas
}

void logsSetup() {
    head = 0;
    count = 0;
    Serial.println("[LOG] buffer inicializado (tam=" + String(LOG_BUFFER_SIZE) + ")");
}

void logAdd(LogType type, const char* msg, const char* data) {
    LogEntry& e = buffer[head];
    e.type = type;
    strncpy(e.message, msg ? msg : "", sizeof(e.message) - 1);
    e.message[sizeof(e.message) - 1] = '\0';
    strncpy(e.data, data ? data : "", sizeof(e.data) - 1);
    e.data[sizeof(e.data) - 1] = '\0';
    e.timestamp = millis();
    head = (head + 1) % LOG_BUFFER_SIZE;
    if (count < LOG_BUFFER_SIZE) count++;
}

uint8_t logsCount() {
    return count;
}

bool logsPeek(int idx, LogEntry& out) {
    if (idx < 0 || idx >= count) return false;
    // Los logs mas recientes primero
    int start = (head - count + LOG_BUFFER_SIZE) % LOG_BUFFER_SIZE;
    int pos = (start + idx) % LOG_BUFFER_SIZE;
    out = buffer[pos];
    return true;
}

void logsClear() {
    head = 0;
    count = 0;
}

const char* logTypeStr(LogType t) {
    switch (t) {
        case LOG_REQUEST:  return "request";
        case LOG_RESPONSE: return "response";
        case LOG_ERROR:    return "error";
        case LOG_INFO:     return "info";
        case LOG_WARN:     return "warn";
        default:           return "info";
    }
}
