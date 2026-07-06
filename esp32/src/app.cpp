// ============================================================================
//  app.cpp -- Logica principal (con WiFi + NTP, sin HTTP en este thread)
// ============================================================================

#include "app.h"
#include "secrets.h"
#include "sensors.h"
#include "actuators.h"
#include "lcd_display.h"
#include "http_task.h"
#include "modelo_edge.h"
#include <WiFi.h>

#define DEBUG_FW 1
#if DEBUG_FW
  #define DBG_PRINT(...)    Serial.printf(__VA_ARGS__)
  #define DBG_PRINTLN(s)    Serial.println(s)
#else
  #define DBG_PRINT(...)    do {} while (0)
  #define DBG_PRINTLN(s)    do {} while (0)
#endif

// --- Estado del override ---
static bool overrideActive    = false;
static int  overrideCommand   = 0;
static char overrideSource[16] = "";

// --- Cache de features para que el LCD se actualice sin esperar al sensado ---
static EdgeFeatures lastFeatures     = {0, 0, 0, 0, 1, false};
static int          lastValveState   = 0;
static int          lastEdgeSignal   = 0;
static const char*  lastSource       = "edge_ai";

static uint32_t bootMs = 0;
static bool     wifiConnected = false;
static int      lastHttpCode  = 0;     // ultimo codigo HTTP (0 = nunca)
static uint32_t lastBackendOk = 0;     // millis() del ultimo 2xx

// Cache de los ultimos valores validos del DHT
static float lastValidTemp = NAN;
static float lastValidHum  = NAN;

// Cache para telemetria inteligente
static int      lastTxSignal = -1;
static float    lastTxSoil   = -99.0f;
static uint32_t lastTxMs     = 0;
static uint32_t lastPollMs   = 0;
static uint32_t lastHbMs     = 0;

// ============================================================================
//  SETUP
// ============================================================================
void app_setup() {
    Serial.begin(115200);
    delay(500);  // reducido de 2s a 0.5s
    bootMs = millis();

    DBG_PRINTLN("");
    DBG_PRINTLN("==================================================");
    DBG_PRINTLN(" ParqueRiego Cono Sur -- Edge AI v2 (DT-12)");
    DBG_PRINTLN("==================================================");

    // === CRITICO: LCD PRIMERO, antes de cualquier cosa ===
    // Si WiFi se cuelga, al menos el LCD muestra algo
    lcdSetup();
    lcdRender(0, 0, 0, 0, 0, false, false, "edge_ai");
    lcdWriteDateTime("--/--/---- --:--:--");
    DBG_PRINTLN("[OK] lcd inicializado");

    // Sensores
    sensorsSetup();
    actuatorsSetup();
    DBG_PRINTLN("[OK] sensores + actuadores");

    // Self-test del modelo IA
    float test1 = me_predict((float[]){25.0f, 25.0f, 60.0f, 12.0f, 6.0f});
    float test2 = me_predict((float[]){70.0f, 22.0f, 80.0f, 12.0f, 6.0f});
    float test3 = me_predict((float[]){45.0f, 28.0f, 65.0f, 14.0f, 1.0f});
    DBG_PRINT("[SELFTEST] -> %.0f / %.0f / %.0f\n", test1, test2, test3);
    DBG_PRINTLN("[OK] modelo_edge.h");

    // Inicia tarea HTTP en core 0 (NO BLOQUEANTE)
    httpTaskStart();

    // WiFi: intentamos conectar, no bloqueamos
    DBG_PRINTLN("[WiFi] conectando (no bloqueante)...");
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    // No esperamos - el loop se encargara de reconectar

    DBG_PRINTLN("[OK] setup completo. Entrando a loop.");
}

// ============================================================================
//  Helper: enviar telemetria solo si vale la pena
// ============================================================================
static bool shouldTransmit(float soil, int signal, uint32_t now) {
    if (signal != lastTxSignal) return true;
    if (fabsf(soil - lastTxSoil) > 2.0f) return true;
    if (now - lastTxMs > 30000) return true;
    return false;
}

// ============================================================================
//  LOOP - corre en core 1, NUNCA se bloquea por HTTP
// ============================================================================
void app_loop() {
    // IMPORTANTE: ceder el control al scheduler de FreeRTOS al inicio.
    // Si una operacion anterior tardo mucho, esto evita que el Task Watchdog
    // (TWDT) reinicie el ESP32. Sin yield(), el loop puede tardar 5+ segundos
    // y disparar el watchdog.
    yield();

    uint32_t now = millis();

    // ============================================================
    // 1) LCD CADA 200ms (PRIORIDAD MAXIMA, sin bloqueos)
    //    Las llamadas HTTP van en otra tarea (core 0).
    //    200ms = 5 fps, suficiente para que se sienta instantaneo.
    // ============================================================
    static uint32_t lastLcd = 0;
    static bool    lastWifiOk = false;
    if (now - lastLcd >= 200) {
        lastLcd = now;
        lastFeatures.soil_moisture = sensorsReadSoilMoisture();
        wifiConnected = (WiFi.status() == WL_CONNECTED);

        // Leer el override actualizado por la tarea HTTP
        overrideActive   = g_overrideActive;
        overrideCommand  = g_overrideCommand;
        if (overrideActive) lastSource = "override";

        // Indicador esquina: * si WiFi OK + backend reciente
        lcdRender(
            lastFeatures.soil_moisture, lastFeatures.air_temperature, lastFeatures.air_humidity,
            lastValveState, lastEdgeSignal,
            overrideActive,
            wifiConnected && httpTaskIsBackendOk(),
            lastSource
        );
        lcdWriteDateTime(sensorsDateTimeStr());
        lastWifiOk = wifiConnected;
    }

    // ============================================================
    // 2) Cada 3s: leer DHT + ejecutar edge AI
    //    DHT22 necesita >= 2s entre lecturas (limite hardware)
    // ============================================================
    static uint32_t lastSensor = 0;
    if (now - lastSensor >= 3000) {
        lastSensor = now;

        float t = NAN, h = NAN;
        bool dht_ok = sensorsReadDht(t, h);
        if (dht_ok) {
            lastValidTemp = t;
            lastValidHum  = h;
        } else if (!isnan(lastValidTemp) && !isnan(lastValidHum)) {
            t = lastValidTemp;
            h = lastValidHum;
        } else {
            t = 20.0f;
            h = 70.0f;
        }

        lastFeatures.air_temperature = t;
        lastFeatures.air_humidity    = h;
        lastFeatures.hour_of_day     = (now / 1000 / 3600) % 24;
        lastFeatures.month           = 6;

        float arr[5] = {
            lastFeatures.soil_moisture,
            lastFeatures.air_temperature,
            lastFeatures.air_humidity,
            (float)lastFeatures.hour_of_day,
            (float)lastFeatures.month
        };
        int8_t sig = me_predict(arr);
        lastEdgeSignal = sig;
        lastValveState = sig;
        actuatorsSetValve(sig);

        // Solo imprime si cambia la decision
        static int8_t prevSig = -1;
        if (sig != prevSig) {
            DBG_PRINT("[loop] moi=%.1f T=%.1f H=%.1f -> %s\n",
                      lastFeatures.soil_moisture, t, h,
                      sig ? "REGAR" : "NO REGAR");
            prevSig = sig;
        }
    }

    // ============================================================
    // 3) Sincronizar NTP (solo si WiFi esta conectado)
    //    Intentar cada 5s hasta que funcione, luego cada 5 min
    // ============================================================
    static uint32_t lastNtp = 0;
    static uint8_t  ntpRetries = 0;
    if (WiFi.status() == WL_CONNECTED) {
        if (now - lastNtp >= 5000) {  // intentar cada 5s
            lastNtp = now;
            if (sensorsSyncNtp(3000)) {  // 3s timeout por intento
                ntpRetries = 0;
            } else {
                ntpRetries++;
                if (ntpRetries > 12) {  // despues de 1 min, re-sync cada 5 min
                    ntpRetries = 12;
                }
            }
        }
    }

    // ============================================================
    // 4) Encolar peticiones HTTP (NO BLOQUEANTE)
    //    La tarea en core 0 las procesa cuando puede.
    // ============================================================
    if (wifiConnected) {
        // 4a) Polling de comandos cada 10s
        if (now - lastPollMs >= 10000) {
            lastPollMs = now;
            httpTaskRequestCommands();
        }

        // 4b) Telemetría inteligente (despues del sensado)
        if (now - lastSensor < 50) {
            if (shouldTransmit(lastFeatures.soil_moisture, lastValveState, now)) {
                // IMPORTANTE: enviar timestamp UTC ISO con Z (no la hora Lima)
                const char* ts = sensorsIsoUtc();
                httpTaskPostTelemetry(
                    lastFeatures.soil_moisture, lastFeatures.air_temperature, lastFeatures.air_humidity,
                    lastFeatures.hour_of_day, lastFeatures.month,
                    lastValveState, lastSource, ts, NODE_ID, FIRMWARE_VERSION
                );
                lastTxMs     = now;
                lastTxSignal = lastValveState;
                lastTxSoil   = lastFeatures.soil_moisture;
            }
        }

        // 4c) Heartbeat cada 60s
        if (now - lastHbMs >= 60000) {
            lastHbMs = now;
            httpTaskPostHeartbeat(NODE_ID, FIRMWARE_VERSION,
                                   actuatorsGetValve(),
                                   (now - bootMs) / 1000);
        }
    }
}
