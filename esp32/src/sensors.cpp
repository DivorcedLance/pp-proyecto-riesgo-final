// ============================================================================
//  sensors.cpp -- Implementacion
// ============================================================================

#include "sensors.h"
#include "secrets.h"
#include <DHT.h>
#include <WiFi.h>
#include <time.h>

namespace {
    DHT dht(PIN_DHT, DHT_TYPE);
    float lastValidTemp = NAN;
    float lastValidHum  = NAN;
    bool  ntp_ok = false;
    char  isoBuffer[24] = "1970-01-01T00:00:00Z";
}

void sensorsSetup() {
    dht.begin();
    delay(200);  // DHT22 warm-up (datasheet: 1-2s, en Wokwi 200ms es suficiente)

    // Configurar NTP. UTC-0 (Lima es UTC-5 pero el modelo no usa la zona,
    // solo hora/mes absolutos).
    configTime(0, 0, "pool.ntp.org", "time.nist.gov", "time.google.com");
}

bool sensorsReadDht(float& temp, float& hum) {
    temp = NAN;
    hum  = NAN;
    // DHT22 a veces falla la primera lectura. Hasta 2 reintentos.
    for (int i = 0; i < 2; i++) {
        float t = dht.readTemperature();
        float h = dht.readHumidity();
        if (!isnan(t) && !isnan(h)) {
            temp = t;
            hum  = h;
            lastValidTemp = t;
            lastValidHum  = h;
            return true;
        }
        delay(50);  // espera corta entre reintentos
    }
    return false;
}

float sensorsReadSoilMoisture() {
    // En Wokwi: potenciometro 0-3.3V mapeado a 0-100%.
    // En produccion: sensor capacitivo SEN0193 / HW-080.
    int raw = analogRead(PIN_MOI_POT);
    float pct = (raw / 4095.0f) * 100.0f;
    if (pct < 0)   pct = 0;
    if (pct > 100) pct = 100;
    return pct;
}

bool sensorsSyncNtp(unsigned long timeout_ms) {
    if (WiFi.status() != WL_CONNECTED) {
        ntp_ok = false;
        return false;
    }
    unsigned long start = millis();
    int tries = 0;
    while (millis() - start < timeout_ms) {
        time_t now = time(nullptr);
        tries++;
        if (now > 1700000000) {  // 2023-11-14 22:13:20 UTC
            struct tm* t = gmtime(&now);
            // Formato ISO 8601 UTC con Z al final (parseable universalmente)
            snprintf(isoBuffer, sizeof(isoBuffer),
                     "%04d-%02d-%02dT%02d:%02d:%02dZ",
                     t->tm_year + 1900, t->tm_mon + 1, t->tm_mday,
                     t->tm_hour, t->tm_min, t->tm_sec);
            ntp_ok = true;
            Serial.printf("[NTP] sincronizado en %d ms (unix=%ld)\n", millis() - start, (long)now);
            return true;
        }
        delay(100);
        yield();
    }
    ntp_ok = false;
    Serial.printf("[NTP] fallo tras %lu ms (%d intentos)\n", timeout_ms, tries);
    return false;
}

// Timestamp en formato ISO 8601 UTC (con Z al final).
// ESTE es el que se envia a Convex, no el del LCD.
const char* sensorsIsoUtc() {
    static char buf[24];
    if (ntp_ok) {
        time_t now = time(nullptr);
        struct tm* t = gmtime(&now);
        snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02dZ",
                 t->tm_year + 1900, t->tm_mon + 1, t->tm_mday,
                 t->tm_hour, t->tm_min, t->tm_sec);
    } else {
        // Fallback: uptime en formato epoch 1970
        unsigned long ms = millis() / 1000;
        snprintf(buf, sizeof(buf), "1970-01-01T%02lu:%02lu:%02luZ",
                 (ms / 3600) % 24, (ms / 60) % 60, ms % 60);
    }
    return buf;
}

void sensorsGetFeatures(EdgeFeatures& out) {
    // 1. Sensores analogicos
    float t = NAN, h = NAN;
    bool  dht_ok = sensorsReadDht(t, h);
    if (!dht_ok && !isnan(lastValidTemp) && !isnan(lastValidHum)) {
        t = lastValidTemp;
        h = lastValidHum;
    } else if (!dht_ok) {
        t = 20.0f;  // fallback seguro
        h = 70.0f;
    }

    out.soil_moisture   = sensorsReadSoilMoisture();
    out.air_temperature = t;
    out.air_humidity    = h;

    // 2. Features temporales desde NTP
    if (ntp_ok) {
        time_t now = time(nullptr);
        struct tm* t2 = gmtime(&now);
        out.hour_of_day   = t2->tm_hour;        // 0-23
        out.month         = t2->tm_mon + 1;      // 1-12
        out.ntp_synced    = true;
    } else {
        // Fallback: usar el tiempo desde el boot (ultimo recurso).
        unsigned long secs = millis() / 1000UL;
        out.hour_of_day    = (secs / 3600UL) % 24UL;
        out.month          = 1;  // enero (placeholder)
        out.ntp_synced     = false;
    }
}

const char* sensorsNtpIso() {
    return isoBuffer;
}

const char* sensorsUptimeIso() {
    // Timestamp basado en uptime (fallback cuando NTP no esta disponible)
    static char buf[24];
    unsigned long ms = millis() / 1000;
    unsigned long d  = ms / 86400UL;
    unsigned long h  = (ms / 3600UL) % 24UL;
    unsigned long m  = (ms / 60UL) % 60UL;
    unsigned long s  = ms % 60UL;
    snprintf(buf, sizeof(buf), "1970-01-%02luT%02lu:%02lu:%02luZ", d + 1, h, m, s);
    return buf;
}

// Formato legible para el LCD: "04/07/2026 14:35:22"
// OPTIMIZADO: cachea el resultado y solo actualiza cuando cambia el segundo
const char* sensorsDateTimeStr() {
    static char buf[20] = "--/--/---- --:--:--";
    static int  lastSecond = -1;

    if (ntp_ok) {
        time_t now = time(nullptr);
        int sec = (int)(now % 60);
        if (sec != lastSecond) {  // solo actualizar 1 vez por segundo
            lastSecond = sec;
            struct tm* t = gmtime(&now);
            // Ajuste a hora de Lima (UTC-5)
            snprintf(buf, sizeof(buf), "%02d/%02d/%04d %02d:%02d:%02d",
                     t->tm_mday, t->tm_mon + 1, t->tm_year + 1900,
                     (t->tm_hour - 5 + 24) % 24,
                     t->tm_min, t->tm_sec);
        }
    }
    return buf;
}
