// ============================================================================
//  real_sensors.cpp -- Lectura de sensores fisicos (modo produccion)
// ============================================================================
//  Lee de los pines analogicos/digitales del ESP32.
//  Si los sensores no estan conectados, devuelve 0 (esto es OK - se puede
//  probar la logica del sistema sin hardware).
// ============================================================================

#include "real_sensors.h"
#include <time.h>
#include <WiFi.h>

// --- Pines (ajusta segun tu wiring) ---
constexpr uint8_t PIN_SOIL_MOISTURE  = 4;   // ADC
constexpr uint8_t PIN_DHT            = 5;   // DHT22 data
constexpr uint8_t PIN_RAIN_SENSOR    = 6;   // digital (LOW = lluvia)

// --- Constantes del ADC (ESP32-S3) ---
constexpr float ADC_VREF       = 3.3f;
constexpr int   ADC_RESOLUTION = 4095;   // 12 bits

// --- Calibracion del sensor de humedad (sensor capacitivo tipico) ---
//   Aire       ≈ 3.0V  →  0% humedad
//   Agua       ≈ 1.0V  → 100% humedad
constexpr float SOIL_DRY_VOLTS  = 3.0f;
constexpr float SOIL_WET_VOLTS  = 1.0f;

namespace {
    bool ready = false;
    uint32_t lastReadMs = 0;
}

void realSensorsSetup() {
    analogReadResolution(12);  // 12 bits
    pinMode(PIN_SOIL_MOISTURE, INPUT);
    pinMode(PIN_RAIN_SENSOR, INPUT_PULLUP);
    ready = true;
    Serial.println("[SENS] sensores reales inicializados (sin DHT - solo soil+rain)");
}

bool realSensorsReady() {
    return ready;
}

void realSensorsGetFeatures(EdgeFeatures& out) {
    uint32_t now = millis();
    if (now - lastReadMs < 1000) {
        // No leer mas de 1 vez por segundo
        return;
    }
    lastReadMs = now;

    // --- Humedad del suelo (ADC → voltaje → %) ---
    int raw = analogRead(PIN_SOIL_MOISTURE);
    float volts = (raw / (float)ADC_RESOLUTION) * ADC_VREF;
    // Mapear voltaje a % (3.0V = seco, 1.0V = mojado)
    float moi = 100.0f * (SOIL_DRY_VOLTS - volts) / (SOIL_DRY_VOLTS - SOIL_WET_VOLTS);
    moi = constrain(moi, 0.0f, 100.0f);

    // --- Temperatura y humedad del aire ---
    // Sin DHT conectado, usamos placeholders (en produccion: dht.readTemperature(), dht.readHumidity())
    float temp = 0.0f;
    float hum  = 0.0f;

    // --- Hora y mes (NTP) ---
    int hour = 12, month = 1;
    bool ntp_synced = false;
    if (WiFi.status() == WL_CONNECTED) {
        time_t tnow = time(nullptr);
        if (tnow > 86400) {  // NTP sincronizado
            struct tm* t = gmtime(&tnow);
            if (t) {
                // Ajuste a Lima (UTC-5). Como gmtime da UTC, restamos 5 horas
                int lima_hour = t->tm_hour - 5;
                if (lima_hour < 0) lima_hour += 24;
                hour = lima_hour;
                month = t->tm_mon + 1;
                ntp_synced = true;
            }
        }
    }

    out.soil_moisture   = moi;
    out.air_temperature = temp;
    out.air_humidity    = hum;
    out.hour_of_day     = hour;
    out.month           = month;
    out.ntp_synced      = ntp_synced;

    // Si el sensor de lluvia detecta agua, refleja en humedad del suelo
    if (digitalRead(PIN_RAIN_SENSOR) == LOW) {
        out.soil_moisture = min(100.0f, out.soil_moisture + 30.0f);
    }
}
