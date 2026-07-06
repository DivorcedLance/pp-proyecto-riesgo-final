// ============================================================================
//  real_sensors.h -- Lectura de sensores fisicos (modo produccion)
// ============================================================================
//  En este modo, el ESP32 lee los sensores reales conectados a sus pines.
//  Si no hay sensores conectados, los valores seran 0.
//
//  Conexiones esperadas (ESP32-S3 dev board):
//    - Humedad del suelo: GPIO 4 (ADC1_CH3) - sensor capacitivo
//    - DHT22 (temperatura + humedad aire): GPIO 5
//    - Lluvia:             GPIO 6 (digital)
//
//  Si no tienes los sensores conectados, los valores seran 0. Esto es esperado
//  en modo "real sensors" sin hardware conectado.
// ============================================================================

#ifndef REAL_SENSORS_H
#define REAL_SENSORS_H

#include <Arduino.h>
#include "sensors_sim.h"  // para reutilizar EdgeFeatures

// --- Funciones ---
void realSensorsSetup();
void realSensorsGetFeatures(EdgeFeatures& out);

// Estado
bool realSensorsReady();

#endif // REAL_SENSORS_H
