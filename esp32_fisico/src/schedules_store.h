// ============================================================================
//  schedules_store.h -- Schedules persistentes en NVS
// ============================================================================
//  Los schedules se guardan en la memoria no volatil (NVS via Preferences)
//  para que persistan aunque se reinicie o pierda WiFi.
//  Estructura de cada schedule:
//    - id (uint8_t)
//    - enabled (bool)
//    - name (string, 24 chars)
//    - days (bitmask: bit 0 = domingo, bit 6 = sabado)
//    - hour (0-23)
//    - minute (0-59)
//    - duration_sec (1-3600)
//    - last_triggered (epoch sec, para no repetir)
// ============================================================================

#ifndef SCHEDULES_STORE_H
#define SCHEDULES_STORE_H

#include <Arduino.h>
#include <stdint.h>

#define MAX_SCHEDULES     8
#define SCHEDULE_NAME_LEN 24

struct Schedule {
    uint8_t id;
    bool    enabled;
    char    name[SCHEDULE_NAME_LEN];
    uint8_t days_mask;       // bitmask: bit 0 = domingo, ..., bit 6 = sabado
    uint8_t hour;
    uint8_t minute;
    uint16_t duration_sec;   // segundos de riego
    uint32_t last_triggered;  // epoch sec, 0 = nunca
};

// --- Funciones publicas ---
void schedulesSetup();
int  schedulesCount();
bool schedulesGet(int idx, Schedule& out);
bool schedulesGetById(uint8_t id, Schedule& out);

// Devuelve un JSON con todos los schedules (para enviar al backend o HTTP)
String schedulesToJson();

// CRUD
bool schedulesAdd(const Schedule& s);
bool schedulesUpdate(uint8_t id, const Schedule& s);
bool schedulesRemove(uint8_t id);
void schedulesClearAll();

// Chequea si hay algun schedule que debe dispararse ahora.
// Si hay uno, lo marca como triggered y retorna true.
//   now_epoch: tiempo unix (segundos)
//   out_idx: indice del schedule disparado (0..MAX_SCHEDULES-1)
bool schedulesTick(uint32_t now_epoch, int& out_idx);

// Helpers
bool isDayInMask(uint8_t mask, uint8_t day_of_week);  // day: 0=domingo

#endif // SCHEDULES_STORE_H
