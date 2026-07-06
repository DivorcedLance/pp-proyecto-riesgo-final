// ============================================================================
//  connectivity.h -- HTTP client para Convex (BaaS) en tarea FreeRTOS
// ============================================================================
//  El HTTP corre en una tarea separada (core 0) para NO BLOQUEAR el loop
//  principal (core 1) que maneja el LCD y los sensores.
//
//  Esquema de comunicacion:
//
//   ESP32 (edge)                    Convex (BaaS)
//   -----------                     --------------
//   POST /telemetry    ---->        accion: telemetry:ingest
//   GET  /commands     <----        accion: commands:read
//   POST /heartbeat    ---->        accion: telemetry:heartbeat
//
//  Estrategia NO BLOQUEANTE:
//    - HTTP corre en core 0 (tarea httpTask)
//    - LCD corre en core 1 (loop principal)
//    - Comunicacion entre tareas via variables atomicas y mutex
// ============================================================================

#ifndef CONNECTIVITY_H
#define CONNECTIVITY_H

#include <Arduino.h>

// --- Configuracion ---
constexpr uint16_t HTTP_TIMEOUT_MS = 3000;   // timeout por intento
constexpr uint8_t  HTTP_RETRIES    = 1;      // 1 intento (rapido)

// --- Endpoints HTTP (relativos a CONVEX_URL) ---
//   /telemetry       POST: enviar lectura de sensores + decision
//   /heartbeat       POST: keep-alive
//   /commands        GET:  leer override activo (force ON/OFF)
//   /schedules       GET:  leer schedules recurrentes
//   /status          GET:  estado del nodo (debug)

// --- Estado HTTP (para debug) ---
extern int g_lastHttpCode;   // ultimo codigo HTTP (0 = nunca)

// --- Funciones publicas ---
void connectivitySetup();

// POST /telemetry
//   moi:     humedad del suelo (%)
//   temp:    temperatura (C)
//   hum:     humedad ambiente (%)
//   hour:    hora del dia (0-23)
//   month:   mes (1-12)
//   signal:  decision final del edge AI o override (0 o 1)
//   source:  "edge_ai" | "override" | "schedule" | "heartbeat"
//   timestamp: ISO 8601 string (NTP o uptime)
//   dev_id:  identificador del dispositivo
//   fw:      version del firmware
// Retorna true si Convex respondio 200/201.
bool postTelemetry(
    float moi, float temp, float hum,
    int   hour, int month,
    int   signal, const char* source,
    const char* timestamp,
    const char* dev_id, const char* fw
);

// POST /heartbeat (keep-alive)
bool postHeartbeat(
    const char* dev_id, const char* fw,
    int   valve, unsigned long uptime_s
);

// GET /commands
//   out_signal: 0 o 1 si hay override activo
//   out_active: true si hay override
//   out_source: "manual" | "schedule" (string corto, no liberes memoria)
//   out_until:  timestamp ISO hasta cuando aplica (o "")
// Retorna true si la consulta fue exitosa.
bool getCommands(
    int& out_signal, bool& out_active,
    char* out_source, size_t source_len,
    char* out_until,  size_t until_len
);

// GET /schedules (para info, no se aplica directamente en este sketch)
bool getSchedules();

// Watchdog de WiFi: reconectar si se cayo
void connectivityWifiWatchdog();

// Estado de conexion
bool isOnline();                  // WiFi + ultimo HTTP < 30s
bool isBackendEverOk();
unsigned long lastBackendOkMs();

#endif // CONNECTIVITY_H
