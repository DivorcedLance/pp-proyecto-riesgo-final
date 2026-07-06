// ============================================================================
//  sensors_sim.h -- Generador de lecturas aleatorias (modo demo)
// ============================================================================
//  Como el ESP32 fisico no tiene sensores conectados (o no los queremos usar),
//  este modulo genera lecturas realistas aleatorias para demostrar el sistema.
//
//  Features simuladas:
//    - soil_moisture:  decrece con el tiempo, se recupera al regar
//    - air_temperature: patron sinusoidal (mas calor al mediodia)
//    - air_humidity:    inversa a la temperatura
//    - hour, month:     reales via NTP
// ============================================================================

#ifndef SENSORS_SIM_H
#define SENSORS_SIM_H

#include <Arduino.h>

// --- Estructura igual a la del modelo IA (mismas 5 features) ---
struct EdgeFeatures {
    float soil_moisture;
    float air_temperature;
    float air_humidity;
    int   hour_of_day;
    int   month;
    bool  ntp_synced;
};

// --- Funciones ---
void sensorsSimSetup();
void sensorsSimGetFeatures(EdgeFeatures& out);

// Llamar en cada loop para reintentar NTP
void sensorsSimNtpLoop();

// --- Control del simulador ---
// Llamar cuando el sistema riega (aumenta la humedad del suelo)
void sensorsSimWaterApplied(int duration_min);

// --- Timestamp ---
const char* sensorsSimIsoUtc();    // ISO 8601 UTC con Z
const char* sensorsSimDateTimeStr();  // formato para terminal

// Estado
bool sensorsSimHasNtp();

#endif // SENSORS_SIM_H
