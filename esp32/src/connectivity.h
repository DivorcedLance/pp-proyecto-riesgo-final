// ============================================================================
//  connectivity.h -- HTTP client simple (sin FreeRTOS)
// ============================================================================
//  Para el ESP32 fisico. Sin tareas paralelas: bloquea el loop principal
//  durante el HTTP, pero como solo se hace cada pocos segundos, no importa.
// ============================================================================

#ifndef CONNECTIVITY_H
#define CONNECTIVITY_H

#include <Arduino.h>

// --- Configuracion ---
constexpr uint16_t HTTP_TIMEOUT_MS = 5000;
constexpr uint8_t  HTTP_RETRIES    = 1;

// --- Funciones ---
void connectivitySetup();   // inicializa WiFi (bloquea hasta conectar)

// POST /telemetry al Convex
bool postTelemetry(
    float moi, float temp, float hum,
    int   hour, int month,
    int   signal, const char* source,
    const char* timestamp,
    const char* dev_id, const char* fw
);

// POST /heartbeat
bool postHeartbeat(
    const char* dev_id, const char* fw,
    int valve, unsigned long uptime_s
);

// GET /commands
bool getCommands(
    int& out_signal, bool& out_active, char* out_source, size_t source_len
);

// GET /schedules (desde el ESP32 al Convex para sincronizar)
bool getSchedulesFromConvex(String& out_json);
// POST /schedule-event (el ESP32 reporta cuando se ejecuto un schedule)
bool postScheduleEvent(uint8_t schedule_id, const char* name, uint16_t duration_sec);

// GET /device-config (consulta la configuracion del dispositivo, incluye simulation_mode)
struct DeviceConfig {
    bool     simulation_mode = false;
    char     firmware[16];
    int64_t  last_seen = 0;
    int64_t  last_heartbeat = 0;
    bool     ok = false;
};
bool getDeviceConfig(DeviceConfig& out);

// POST /logs (envia el buffer de logs al backend)
bool postDeviceLogs(int max_logs = 20);

// Estado
bool isOnline();
bool isBackendEverOk();
int  getLastHttpCode();

// --- Servidor HTTP local del ESP32 (opcional, para debug) ---
void connectivityHttpServerSetup();
void connectivityHttpServerLoop();

#endif // CONNECTIVITY_H
