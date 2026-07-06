// ============================================================================
//  http_task.h -- Tarea FreeRTOS para HTTP no bloqueante
// ============================================================================
//  Esta tarea corre en el core 0 del ESP32 y maneja TODAS las llamadas HTTP.
//  Asi, el loop principal (core 1) que maneja el LCD y los sensores
//  nunca se bloquea por latencia de red.
//
//  Comunicacion entre tareas:
//    - Loop -> Tarea HTTP: cola de mensajes (encolar telemetría, comandos, hb)
//    - Tarea HTTP -> Loop: variables atomicas (ultimo HTTP code, override activo)
//
//  Uso:
//    httpTaskStart();   // llamada 1 vez desde app_setup()
//    httpTaskPostTelemetry(...);   // encolar para enviar
//    httpTaskPostHeartbeat(...);
//    httpTaskRequestCommands();   // encolar polling
//    httpTaskIsBackendOk();       // consultar estado
//    g_overrideActive, g_overrideCommand  // leer resultado de commands
// ============================================================================

#ifndef HTTP_TASK_H
#define HTTP_TASK_H

#include <Arduino.h>
#include <stdint.h>

// --- Configuracion ---
constexpr uint16_t HTTP_TIMEOUT_MS = 3000;   // timeout por intento
constexpr uint8_t  HTTP_RETRIES    = 1;      // 1 intento (rapido)

// Estado del override (actualizado por la tarea HTTP)
extern volatile bool     g_overrideActive;
extern volatile int      g_overrideCommand;
extern volatile uint32_t g_lastHttpCode;
extern volatile uint32_t g_lastBackendOkMs;
extern volatile bool     g_backendEverOk;

// Inicia la tarea HTTP en core 0
void httpTaskStart();

// Encolar peticiones (retornan inmediatamente)
void httpTaskPostTelemetry(
    float moi, float temp, float hum,
    int   hour, int month,
    int   signal, const char* source,
    const char* timestamp,
    const char* dev_id, const char* fw
);

void httpTaskPostHeartbeat(
    const char* dev_id, const char* fw,
    int valve, unsigned long uptime_s
);

void httpTaskRequestCommands();

// Utilidades
bool httpTaskIsBackendOk();

#endif // HTTP_TASK_H
