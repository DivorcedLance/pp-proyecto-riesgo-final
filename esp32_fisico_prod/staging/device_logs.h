// ============================================================================
//  device_logs.h -- Buffer de logs del dispositivo (para enviar al backend)
// ============================================================================
//  Los logs se acumulan en un buffer circular y se envian periodicamente
//  al backend (POST /logs). Esto permite ver en el frontend que esta
//  haciendo el ESP32 en vivo.
// ============================================================================

#ifndef DEVICE_LOGS_H
#define DEVICE_LOGS_H

#include <Arduino.h>

// --- Tipos de log ---
enum LogType {
    LOG_REQUEST  = 0,
    LOG_RESPONSE = 1,
    LOG_ERROR    = 2,
    LOG_INFO     = 3,
    LOG_WARN     = 4,
};

// Buffer circular
constexpr uint8_t LOG_BUFFER_SIZE = 40;

struct LogEntry {
    LogType     type;
    char        message[64];
    char        data[64];   // info extra (status code, body, etc.)
    uint32_t    timestamp;
};

// --- Funciones ---
void logsSetup();
void logAdd(LogType type, const char* msg, const char* data = "");

// Acceso al buffer (para envio periodico)
uint8_t logsCount();
bool logsPeek(int idx, LogEntry& out);
void logsClear();

// Helpers
const char* logTypeStr(LogType t);

#endif // DEVICE_LOGS_H
