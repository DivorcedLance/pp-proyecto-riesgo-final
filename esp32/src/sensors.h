// ============================================================================
//  sensors.h -- Lectura de sensores (DHT22 + soil capacitivo + NTP)
// ============================================================================
//  Encapsula la lectura robusta de cada sensor fisico y la sincronizacion
//  con NTP para obtener hora/mes (features temporales del modelo).
//
//  El modelo de IA espera 5 features en este orden:
//    [0] soil_moisture   (%)        - sensor capacitivo
//    [1] air_temperature (C)        - DHT22
//    [2] air_humidity    (%)        - DHT22 (mismo sensor)
//    [3] hour_of_day     (0-23)     - NTP via WiFi
//    [4] month           (1-12)     - NTP via WiFi
// ============================================================================

#ifndef SENSORS_H
#define SENSORS_H

#include <Arduino.h>
#include <DHT.h>
#include <time.h>

// --- Configuracion de pines ---
constexpr uint8_t PIN_DHT       = 4;     // DHT22 data (OneWire)
constexpr uint8_t PIN_MOI_POT   = 34;    // Soil moisture (pot en Wokwi)

// --- Tipo de sensor DHT ---
constexpr uint8_t DHT_TYPE      = DHT22;

// --- Estructura de features que espera el modelo ---
struct EdgeFeatures {
    float soil_moisture;     // [0, 100]   %
    float air_temperature;   // [10, 35]   C
    float air_humidity;      // [30, 100]  %
    int   hour_of_day;       // [0, 23]
    int   month;             // [1, 12]
    bool  ntp_synced;        // true si la hora viene de NTP, false si es del boot
};

// --- Funciones publicas ---
void sensorsSetup();
bool sensorsReadDht(float& temp, float& hum);      // robusto, con reintentos
float sensorsReadSoilMoisture();                    // 0-100 % (instantaneo, analogo)
bool sensorsSyncNtp(unsigned long timeout_ms = 10000);
void sensorsGetFeatures(EdgeFeatures& out);
const char* sensorsUptimeIso();                     // timestamp ISO 8601 (fallback)
const char* sensorsNtpIso();                        // timestamp ISO 8601 UTC con Z
const char* sensorsIsoUtc();                         // alias del mismo (para Convex)
const char* sensorsDateTimeStr();                   // "04/07/2026 14:35:22" para el LCD (hora Lima)

#endif // SENSORS_H
