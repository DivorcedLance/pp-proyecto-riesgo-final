// ============================================================================
//  sensors_sim.cpp -- Generador de lecturas aleatorias realistas
// ============================================================================

#include "sensors_sim.h"
#include <WiFi.h>
#include <time.h>
#include <math.h>

namespace {
    // Estado interno del simulador
    float    simSoil         = 45.0f;  // % inicial
    uint32_t lastSimUpdate   = 0;
    uint32_t simStartMs      = 0;
    char     isoBuffer[24]   = "1970-01-01T00:00:00Z";
    bool     ntp_ok          = false;
    float    lastRiegoBoost  = 0.0f;   // cuanto se rego recientemente
    uint32_t lastRiegoMs     = 0;

    // Actualizar humedad del suelo (decrece con el tiempo, mas calor = mas decremento)
    void updateSoil(float tempC) {
        uint32_t now = millis();
        float dt_min = (now - lastSimUpdate) / 60000.0f;
        lastSimUpdate = now;
        if (dt_min <= 0) return;
        // Tasa de evaporacion: 0.5% por hora a 20C, escala con temperatura
        float evapRate = 0.5f * (tempC / 20.0f);  // % por hora
        float delta = -(evapRate * dt_min / 60.0f);

        // Sumar el efecto del riego reciente
        if (lastRiegoBoost > 0) {
            uint32_t elapsed = now - lastRiegoMs;
            // Absorcion: 50% en los primeros 5min, resto en 1h
            float absorbed = (elapsed < 300000) ? lastRiegoBoost * 0.5f * (elapsed / 300000.0f)
                          : lastRiegoBoost * (1.0f - exp(-(elapsed - 300000) / 600000.0f));
            simSoil += absorbed * dt_min / 60.0f;
            lastRiegoBoost -= absorbed * dt_min / 60.0f;
            if (lastRiegoBoost < 0) lastRiegoBoost = 0;
        }

        simSoil += delta;
        if (simSoil < 5.0f)  simSoil = 5.0f;
        if (simSoil > 95.0f) simSoil = 95.0f;
    }

    // Temperatura con patron sinusoidal (min 16C a las 6am, max 28C a las 2pm)
    float simTemperature(int hour) {
        float t = 22.0f + 6.0f * sin((hour - 8) * 3.14159f / 12.0f);
        // Ruido aleatorio +/- 1 grado
        t += (random(-100, 100) / 100.0f);
        return t;
    }

    // Humedad inversa a temperatura (mas calor = menos humedad)
    float simHumidity(float tempC) {
        float h = 85.0f - (tempC - 16.0f) * 2.5f;
        h += (random(-50, 50) / 10.0f);  // ruido +/- 5%
        if (h < 30.0f) h = 30.0f;
        if (h > 98.0f) h = 98.0f;
        return h;
    }
}

void sensorsSimSetup() {
    simStartMs = millis();
    lastSimUpdate = simStartMs;
    randomSeed(analogRead(0) ^ micros());  // semilla aleatoria del ruido analogico
    Serial.println("[SIM] sensores simulados iniciados");
    Serial.printf("[SIM] humedad suelo inicial: %.1f%%\n", simSoil);
    Serial.println("[SIM] (la hora aparecera cuando se sincronice NTP)");
}

// Loop que reintenta NTP cada vez que se llama
// Pensado para ser llamado desde el loop principal del sketch
void sensorsSimNtpLoop() {
    if (ntp_ok) {
        // Ya tenemos hora. Re-sincronizar cada 10 min
        static uint32_t lastResync = 0;
        if (millis() - lastResync < 600000) return;
        lastResync = millis();
    }

    if (WiFi.status() != WL_CONNECTED) return;

    static uint32_t lastTry = 0;
    static uint8_t  tries  = 0;
    if (millis() - lastTry < 3000) return;  // esperar 3s entre intentos
    lastTry = millis();

    tries++;
    // Probar diferentes servidores NTP
    static const char* servers[] = {
        "pool.ntp.org",
        "time.nist.gov",
        "time.google.com",
        "south-america.pool.ntp.org",
        "pe.pool.ntp.org",
    };
    static uint8_t srvIdx = 0;
    const char* server = servers[srvIdx % 5];
    srvIdx++;

    Serial.printf("[NTP] intento %d con %s...\n", tries, server);
    configTime(0, 0, server);

    struct tm t;
    if (getLocalTime(&t, 2000)) {
        ntp_ok = true;
        time_t now = time(nullptr);
        Serial.printf("[NTP] sincronizado! unix=%ld\n", (long)now);
    } else {
        if (tries == 1 || tries % 10 == 0) {
            Serial.printf("[NTP] fallo (intento %d)\n", tries);
        }
    }
}

bool sensorsSimHasNtp() {
    return ntp_ok;
}

void sensorsSimGetFeatures(EdgeFeatures& out) {
    // NTP se sincroniza en sensorsSimNtpLoop() (llamado desde el loop principal)
    // Aqui solo leemos la hora actual si esta disponible

    // 2. Calcular hora y mes
    int hour, month;
    if (ntp_ok) {
        time_t now = time(nullptr);
        struct tm* t = gmtime(&now);
        hour  = t->tm_hour;
        month = t->tm_mon + 1;
    } else {
        // Sin NTP: estimar hora desde millis() para que las features tengan sentido
        uint32_t sec = millis() / 1000;
        hour = (sec / 3600) % 24;
        month = 7;  // julio (placeholder)
    }
    out.hour_of_day = hour;
    out.month       = month;
    out.ntp_synced  = ntp_ok;

    // 3. Generar lecturas realistas
    float tempC = simTemperature(hour);
    updateSoil(tempC);
    out.soil_moisture   = simSoil + (random(-20, 20) / 10.0f);  // ruido +/- 2%
    out.air_temperature = tempC;
    out.air_humidity    = simHumidity(tempC);
    if (out.soil_moisture < 5.0f) out.soil_moisture = 5.0f;
    if (out.soil_moisture > 95.0f) out.soil_moisture = 95.0f;
}

void sensorsSimWaterApplied(int duration_min) {
    // Un riego de 15 min aumenta la humedad ~15%
    float boost = (float)duration_min * 1.0f;
    lastRiegoBoost += boost;
    lastRiegoMs = millis();
    Serial.printf("[SIM] riego aplicado: +%.0f%% humedad\n", boost);
}

const char* sensorsSimIsoUtc() {
    if (ntp_ok) {
        time_t now = time(nullptr);
        struct tm* t = gmtime(&now);
        snprintf(isoBuffer, sizeof(isoBuffer),
                 "%04d-%02d-%02dT%02d:%02d:%02dZ",
                 t->tm_year + 1900, t->tm_mon + 1, t->tm_mday,
                 t->tm_hour, t->tm_min, t->tm_sec);
    } else {
        unsigned long ms = millis() / 1000;
        snprintf(isoBuffer, sizeof(isoBuffer),
                 "1970-01-01T%02lu:%02lu:%02luZ",
                 (ms / 3600) % 24, (ms / 60) % 60, ms % 60);
    }
    return isoBuffer;
}

const char* sensorsSimDateTimeStr() {
    if (ntp_ok) {
        time_t now = time(nullptr);
        struct tm* t = gmtime(&now);
        char buf[24];
        // Hora de Lima (UTC-5)
        int limaHour = (t->tm_hour - 5 + 24) % 24;
        snprintf(buf, sizeof(buf), "%02d/%02d/%04d %02d:%02d:%02d",
                 t->tm_mday, t->tm_mon + 1, t->tm_year + 1900,
                 limaHour, t->tm_min, t->tm_sec);
        return strdup(buf);
    } else {
        return "1970-01-01 00:00:00 (sin NTP)";
    }
}
