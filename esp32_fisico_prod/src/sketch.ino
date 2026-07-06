// ============================================================================
//  sketch.ino -- ParqueRiego Cono Sur (ESP32 FISICO + modo dual)
// ============================================================================
//  v3: modo dual (sensores reales / simulados), sin LED, logs al backend
// ============================================================================

#include <Arduino.h>
#include <ArduinoJson.h>
#include "secrets.h"
#include "sensors_sim.h"
#include "real_sensors.h"
#include "connectivity.h"
#include "schedules_store.h"
#include "device_logs.h"
#include <WiFi.h>
#include <time.h>

// --- Periodos ---
constexpr uint16_t SENSOR_PERIOD_MS = 5000;     // ciclo de lectura
constexpr uint16_t PRINT_PERIOD_MS = 1000;     // impresion en terminal
constexpr uint32_t POLL_PERIOD_MS  = 10000;    // polling de comandos (override)
constexpr uint32_t SCHEDULES_SYNC_MS = 30000;  // descarga de schedules desde Convex
constexpr uint32_t HEARTBEAT_MS   = 60000;     // heartbeat
constexpr uint32_t CONFIG_SYNC_MS = 60000;     // descarga de device-config
constexpr uint32_t LOGS_SEND_MS   = 15000;     // envio de logs al backend

// --- Estado del ESP32 ---
static uint32_t bootMs          = 0;
static uint32_t lastSensorMs    = 0;
static uint32_t lastPrintMs     = 0;
static uint32_t lastPollMs      = 0;
static uint32_t lastSchedulesSync = 0;
static uint32_t lastHeartbeat   = 0;
static uint32_t lastConfigSync  = 0;
static uint32_t lastLogsSend    = 0;

static EdgeFeatures lastFeatures = {0, 0, 0, 0, 1, false};
static int          lastSignal   = 0;       // 0 = no regar, 1 = regar
static const char*  lastSource   = "edge_ai";

// Modo de operacion (false = sensores reales, true = simulados)
static bool         simulation_mode = false;
static char         fwVersion[16] = "";

// Override desde el backend
static bool     overrideActive    = false;
static int      overrideCommand   = 0;
static char     overrideSource[16] = "";

// Schedule en ejecucion
static int      activeScheduleIdx = -1;
static uint32_t scheduleStartMs   = 0;
static uint16_t scheduleDurationSec = 0;

// Telemetria inteligente
static int      lastTxSignal = -1;
static float    lastTxSoil   = -99.0f;
static uint32_t lastTxMs     = 0;

// ============================================================================
//  Decidir si regar
// ============================================================================
int decideIrrigation() {
    // Prioridad 1: override desde la nube
    if (overrideActive) {
        lastSource = "override";
        return overrideCommand;
    }

    // Prioridad 2: schedule activo
    if (activeScheduleIdx >= 0) {
        lastSource = "schedule";
        return 1;  // regar durante la duracion del schedule
    }

    // Prioridad 3: edge AI
    lastSource = "edge_ai";
    int h = lastFeatures.hour_of_day;
    bool horaOK = (h >= 5 && h <= 10) || (h >= 17 && h <= 22);

    float umbral = (lastFeatures.month >= 12 || lastFeatures.month <= 3) ? 45.0f
                : (lastFeatures.month >= 6 && lastFeatures.month <= 9) ? 30.0f
                : 38.0f;

    if (!horaOK) return 0;
    if (lastFeatures.soil_moisture < umbral) return 1;
    if (lastFeatures.air_temperature > 27.0f && lastFeatures.soil_moisture < 60.0f && h >= 5 && h <= 10) return 1;
    return 0;
}

// ============================================================================
//  Tabla de estado (todo en columnas fijas, no parpadea)
// ============================================================================
void printStatusTable() {
    Serial.println();
    Serial.println("+--------------------------------------------------------------+");

    // Linea 1: nombre + estado
    Serial.printf("| SISTEMA DE RIEGO -- %s%s|\n", NODE_ID,
                  strlen(NODE_ID) < 26 ? "                        " + String(strlen(NODE_ID)).toInt() : "");

    Serial.println("+--------------------------------------------------------------+");

    // Reloj + WiFi
    char horaBuf[24];
    strncpy(horaBuf, sensorsSimDateTimeStr(), 20);
    horaBuf[20] = '\0';
    Serial.printf("|  Hora: %-20s   WiFi: %s (%d dBm) |\n",
                  horaBuf,
                  WiFi.status() == WL_CONNECTED ? "OK " : "NO ",
                  WiFi.status() == WL_CONNECTED ? (int)WiFi.RSSI() : 0);

    // Backend + Modo
    Serial.printf("|  Backend: %s (HTTP=%d)  Modo: %s%s   |\n",
                  isOnline() ? "OK         " : "NO        ",
                  getLastHttpCode(),
                  simulation_mode ? "SIMULACION" : "REAL      ",
                  "           ");

    // Override + Schedules
    Serial.printf("|  Override: %s  Schedules NVS: %d  Logs pendientes: %d  |\n",
                  overrideActive ? "ACTIVO    " : "no       ",
                  schedulesCount(),
                  logsCount());

    Serial.println("+-------------------------- SENSORES -----------------------+");
    Serial.printf("|  Humedad suelo: %5.1f %%    (umbral: 30%%)        |\n", lastFeatures.soil_moisture);
    Serial.printf("|  Temperatura:   %5.1f C                          |\n", lastFeatures.air_temperature);
    Serial.printf("|  Humedad aire:  %5.1f %%                         |\n", lastFeatures.air_humidity);
    Serial.printf("|  Hora del dia:  %02d:00      Mes: %d                |\n", lastFeatures.hour_of_day, lastFeatures.month);

    Serial.println("+-------------------------- DECISION -----------------------+");

    // Decisión y motivo (siempre 1 línea)
    const char* motivo = lastSource;
    if (overrideActive) motivo = "override";
    if (activeScheduleIdx >= 0) motivo = "schedule";

    char decLine[20];
    if (lastSignal == 1) {
        snprintf(decLine, sizeof(decLine), "REGAR    ");
    } else {
        snprintf(decLine, sizeof(decLine), "NO REGAR ");
    }
    Serial.printf("|  %s  fuente: %-9s                       |\n",
                  decLine, motivo);

    // 3 líneas fijas: schedule, override, razon
    if (activeScheduleIdx >= 0) {
        Schedule s;
        if (schedulesGet(activeScheduleIdx, s)) {
            uint32_t elapsed = (millis() - scheduleStartMs) / 1000;
            uint32_t remaining = (s.duration_sec > elapsed) ? (s.duration_sec - elapsed) : 0;
            Serial.printf("|  Schedule: '%-15s' restantes:%3lus    |\n",
                          s.name, remaining);
        }
    } else {
        Serial.println("|  Schedule: -- (ninguno activo)                  |");
    }

    if (overrideActive) {
        Serial.printf("|  Override: cmd=%d  src=%-10s              |\n",
                      overrideCommand, overrideSource);
    } else {
        Serial.println("|  Override: -- (no)                            |");
    }

    // Razon siempre
    float umbral = (lastFeatures.month >= 12 || lastFeatures.month <= 3) ? 45.0f
                : (lastFeatures.month >= 6 && lastFeatures.month <= 9) ? 30.0f
                : 38.0f;
    int h = lastFeatures.hour_of_day;
    bool horaOK = (h >= 5 && h <= 10) || (h >= 17 && h <= 22);
    if (lastSignal == 1) {
        Serial.printf("|  Razon:    MOI %.1f%% < %.0f%%  hora OK         |\n",
                      lastFeatures.soil_moisture, umbral);
    } else if (!horaOK) {
        Serial.printf("|  Razon:    hora %02d:00 fuera de horario    |\n", h);
    } else {
        Serial.printf("|  Razon:    MOI %.1f%% >= %.0f%% (umbral)     |\n",
                      lastFeatures.soil_moisture, umbral);
    }

    Serial.println("+--------------------------------------------------------------+");
}

// ============================================================================
//  Imprimir todos los schedules descargados (con detalles)
// ============================================================================
void printSchedules() {
    int n = schedulesCount();
    Serial.println();
    Serial.println("+--------------------------------------------------------------+");
    Serial.printf ("|  SCHEDULES EN NVS (%d)                               |\n", n);
    Serial.println("+--------------------------------------------------------------+");
    if (n == 0) {
        Serial.println("|  (ninguno)                                              |");
        Serial.println("+--------------------------------------------------------------+");
        return;
    }
    Serial.println("| id | nombre              | dias       | hora | dur  |");
    Serial.println("+----+---------------------+------------+------+------+");
    const char* dn[] = {"D", "L", "M", "X", "J", "V", "S"};
    for (int i = 0; i < n; i++) {
        Schedule s;
        if (!schedulesGet(i, s)) continue;
        char dias[12] = "----------";
        for (int d = 0; d < 7; d++) {
            if ((s.days_mask >> d) & 1) dias[d] = dn[d][0];
        }
        Serial.printf("| %2d | %-19s | %-10s | %02d:%02d | %2dm |\n",
                      s.id, s.name, dias, s.hour, s.minute, s.duration_sec / 60);
    }
    Serial.println("+----+---------------------+------------+------+------+");
    Serial.println("| Detalles:                                              |");
    for (int i = 0; i < n; i++) {
        Schedule s;
        if (!schedulesGet(i, s)) continue;
        // Calcular proxima ejecucion
        time_t now = time(nullptr);
        struct tm* tnow = gmtime(&now);
        if (tnow) {
            int currMin = tnow->tm_hour * 60 + tnow->tm_min;
            int targetMin = s.hour * 60 + s.minute;
            int diff = targetMin - currMin;
            if (diff <= 0) diff += 24 * 60;
            Serial.printf("|  #%d '%s' | prox: en ~%dh%02dm (si manana)|\n",
                          s.id, s.name, diff / 60, diff % 60);
        } else {
            Serial.printf("|  #%d '%s' | (sin hora NTP)\n", s.id, s.name);
        }
    }
    Serial.println("+--------------------------------------------------------------+");
}

// ============================================================================
//  Disparar un trigger manualmente (test)
// ============================================================================
static void triggerScheduleManually(uint8_t id) {
    Schedule s;
    if (!schedulesGetById(id, s)) {
        Serial.printf("[SCH] no existe id=%d\n", id);
        return;
    }
    activeScheduleIdx = id - 1;  // 0-based
    scheduleStartMs = millis();
    scheduleDurationSec = s.duration_sec;
    Serial.printf("[SCH] trigger manual: #%d '%s' dur=%ds\n",
                  s.id, s.name, s.duration_sec);
    // Forzar senial
    lastSignal = 1;
    applyValve(1, "schedule_manual");
    printDecision();
}

// Trigger desde el Serial Monitor
static void checkSerialCommands() {
    static char buf[64];
    static uint8_t idx = 0;
    while (Serial.available() && idx < sizeof(buf) - 1) {
        char c = Serial.read();
        if (c == '\n' || c == '\r') {
            if (idx > 0) {
                buf[idx] = '\0';
                if (strncmp(buf, "trigger ", 8) == 0) {
                    uint8_t id = atoi(buf + 8);
                    if (id > 0) triggerScheduleManually(id);
                    else Serial.println("[SCH] uso: trigger <id>");
                } else if (strcmp(buf, "schedules") == 0) {
                    printSchedules();
                } else if (strcmp(buf, "help") == 0) {
                    Serial.println("Comandos:");
                    Serial.println("  schedules  - lista schedules descargados");
                    Serial.println("  trigger N  - dispara manualmente el schedule N");
                    Serial.println("  help       - muestra esta ayuda");
                }
            }
            idx = 0;
        } else if (c >= 32 && c < 127) {
            buf[idx++] = c;
        }
    }
}

// ============================================================================
//  Aplicar senial al relay (simulado: solo imprime + LED)
// ============================================================================
void applyValve(int signal, const char* source) {
    if (signal == lastSignal && signal == 0) return;  // no cambio
    if (signal != lastSignal) {
        Serial.printf("[ACT] senial=%d fuente=%s\n", signal, source);
    }
    lastSignal = signal;

    if (signal) {
        sensorsSimWaterApplied(15);  // simular efecto
    }
    // LED: fijo cuando hay actividad (riego o override)
    updateLed();
}

// Helper: imprime un resumen de la decision actual
void printDecision() {
    const char* motivo = lastSource;
    if (overrideActive) motivo = "override";
    if (activeScheduleIdx >= 0) motivo = "schedule";

    Serial.printf("[DEC] %s | motivo: %s | MOI: %.1f%% | T: %.1fC | H: %d:00 | M:%d\n",
                  lastSignal ? "REGAR    " : "NO REGAR ",
                  motivo,
                  lastFeatures.soil_moisture,
                  lastFeatures.air_temperature,
                  lastFeatures.hour_of_day,
                  lastFeatures.month);
}

// v3: ya no hay LED - el dispositivo en modo produccion no tiene indicador visible
// Las llamadas a updateLed() se eliminaron del loop
static void updateLed() {
    // No-op
}

// ============================================================================
//  Sincronizar schedules desde Convex (cada 30s)
// ============================================================================
static void syncSchedulesFromConvex() {
    String json;
    Serial.println("[SCH] intentando descargar de Convex...");
    if (!getSchedulesFromConvex(json)) {
        Serial.printf("[SCH] sync fallo: no se pudo descargar de Convex (HTTP code: %d)\n", getLastHttpCode());
        return;
    }
    Serial.printf("[SCH] recibidos %d bytes\n", json.length());

    // El endpoint /schedules devuelve un array directo, no un objeto
    DynamicJsonDocument doc(4096);
    if (deserializeJson(doc, json) != DeserializationError::Ok) {
        Serial.println("[SCH] sync fallo: JSON invalido");
        return;
    }

    JsonArray arr;
    if (doc.is<JsonArray>()) {
        arr = doc.as<JsonArray>();
    } else if (doc["schedules"].is<JsonArray>()) {
        arr = doc["schedules"].as<JsonArray>();
    } else {
        Serial.println("[SCH] sync: formato no esperado");
        Serial.print("[SCH] respuesta cruda: ");
        Serial.println(json.substring(0, 200));
        return;
    }

    Serial.printf("[SCH] %d schedules recibidos\n", arr.size());

    // Reemplaza la lista local con la de Convex
    // IMPORTANTE: cada schedule de Convex puede tener N triggers
    // Aplanamos: cada trigger de Convex se convierte en un schedule del ESP32
    schedulesClearAll();
    int count = 0;
    for (JsonObject obj : arr) {
        bool parentEnabled = obj["enabled"] | true;
        String parentName  = obj["name"] | "Sin nombre";

        // Nuevo formato: leer el array "triggers"
        JsonArray triggers = obj["triggers"].as<JsonArray>();
        if (triggers.isNull() || triggers.size() == 0) {
            // Compatibilidad hacia atras: schedule plano (sin triggers)
            Schedule s = {};
            s.id      = ++count;
            s.enabled = parentEnabled;
            snprintf(s.name, sizeof(s.name), "%s", parentName.c_str());
            // Days: leer top-level o por defecto
            s.days_mask = 0x7F;
            JsonArray daysArr = obj["days"].as<JsonArray>();
            if (!daysArr.isNull()) {
                s.days_mask = 0;
                for (int d : daysArr) {
                    if (d >= 0 && d <= 6) s.days_mask |= (1 << d);
                }
            }
            s.hour         = obj["hour"] | 6;
            s.minute       = obj["minute"] | 0;
            s.duration_sec = (obj["duration_min"] | 10) * 60;
            if (schedulesAdd(s)) {
                Serial.printf("[SCH] +#%d '%s' dias=0x%02X %02d:%02d %ds\n",
                              s.id, s.name, s.days_mask, s.hour, s.minute, s.duration_sec);
            }
            continue;
        }

        // Formato nuevo: un schedule con multiples triggers
        for (JsonObject trig : triggers) {
            Schedule s = {};
            s.id      = ++count;
            s.enabled = parentEnabled;
            // Nombre: "ParentName #1", "ParentName #2", etc.
            const char* tname = trig["name"] | "";
            if (strlen(tname) > 0) {
                snprintf(s.name, sizeof(s.name), "%s", tname);
            } else {
                snprintf(s.name, sizeof(s.name), "%s #%d", parentName.c_str(), s.id);
            }
            // Days array [0-6] → bitmask
            s.days_mask = 0;
            JsonArray daysArr = trig["days"].as<JsonArray>();
            if (daysArr.isNull() || daysArr.size() == 0) {
                s.days_mask = 0x7F;
            } else {
                for (int d : daysArr) {
                    if (d >= 0 && d <= 6) s.days_mask |= (1 << d);
                }
            }
            s.hour         = trig["hour"] | 6;
            s.minute       = trig["minute"] | 0;
            s.duration_sec = (trig["duration_min"] | 10) * 60;
            if (schedulesAdd(s)) {
                Serial.printf("[SCH] +#%d '%s' dias=0x%02X %02d:%02d %ds\n",
                              s.id, s.name, s.days_mask, s.hour, s.minute, s.duration_sec);
            }
        }
    }
    Serial.printf("[SCH] %d schedules guardados en NVS\n", count);
    printSchedules();
}

// ============================================================================
//  Setup
// ============================================================================
void setup() {
    Serial.begin(115200);
    delay(1000);
    bootMs = millis();

    Serial.println();
    Serial.println("########################################################");
    Serial.println("#  ParqueRiego Cono Sur - ESP32 FISICO v3            #");
    Serial.println("#  - Modo dual: REAL (sensores) / SIMULACION          #");
    Serial.println("#  - Schedules persistentes (NVS)                     #");
    Serial.println("#  - Logs al backend (POST /logs)                     #");
    Serial.println("#  - HTTP a Convex                                    #");
    Serial.println("########################################################");
    Serial.printf ("#  Node ID:  %s\n", NODE_ID);
    Serial.printf ("#  Firmware: %s\n", FIRMWARE_VERSION);
    Serial.printf ("#  Backend:  %s\n", CONVEX_URL);
    Serial.println("########################################################");

    logsSetup();
    realSensorsSetup();
    sensorsSimSetup();
    schedulesSetup();

    connectivitySetup();

    // Inicializar servidor HTTP local (debug)
    if (WiFi.status() == WL_CONNECTED) {
        connectivityHttpServerSetup();
    }

    logAdd(LOG_INFO, "Boot", FIRMWARE_VERSION);

    // Inicializar: leer device-config (puede activar modo simulacion)
    if (WiFi.status() == WL_CONNECTED) {
        DeviceConfig cfg;
        if (getDeviceConfig(cfg)) {
            simulation_mode = cfg.simulation_mode;
            strncpy(fwVersion, cfg.firmware, sizeof(fwVersion) - 1);
            fwVersion[sizeof(fwVersion) - 1] = '\0';
            Serial.printf("[CFG] modo=%s firmware=%s\n",
                          simulation_mode ? "SIMULACION" : "REAL", fwVersion);
            logAdd(LOG_INFO, "device-config OK",
                   simulation_mode ? "sim=on" : "sim=off");
        }
    }

    // Inicializar con la primera lectura
    readSensors();
    lastSignal = decideIrrigation();
    applyValve(lastSignal, lastSource);
    printStatusTable();
    Serial.println();
    Serial.println(">> Sistema activo. Esperando comandos del backend.");
}

// Leer sensores: reales o simulados segun el modo
static void readSensors() {
    if (simulation_mode) {
        sensorsSimGetFeatures(lastFeatures);
    } else {
        realSensorsGetFeatures(lastFeatures);
        // Si NTP no esta sincronizado, los valores de hora/mes son 0/1
        // Para el edge AI, hora=0 y mes=1 pueden hacer que no riegue
        // En modo real sin NTP, usa los del simulador
        if (lastFeatures.hour_of_day == 12 && lastFeatures.month == 1 && !lastFeatures.ntp_synced) {
            // No hay NTP, usar hora local
            time_t tnow = time(nullptr);
            if (tnow > 86400) {
                struct tm* t = gmtime(&tnow);
                if (t) {
                    lastFeatures.hour_of_day = t->tm_hour - 5;
                    if (lastFeatures.hour_of_day < 0) lastFeatures.hour_of_day += 24;
                    lastFeatures.month = t->tm_mon + 1;
                    lastFeatures.ntp_synced = true;
                }
            }
        }
    }
}

// ============================================================================
//  Loop
// ============================================================================
void loop() {
    uint32_t now = millis();

    // 0) Servidor HTTP local (responde a /api/state, /)
    connectivityHttpServerLoop();

    // 0.3) Comandos Serial: "schedules", "trigger N", "help"
    checkSerialCommands();

    // 0.5) NTP: reintentar cada 3s hasta sincronizar (solo en modo simulacion)
    if (simulation_mode) {
        sensorsSimNtpLoop();
    }

    // 1) Imprimir tabla cada 1s
    if (now - lastPrintMs >= PRINT_PERIOD_MS) {
        lastPrintMs = now;
        printStatusTable();
    }

    // 2) Sensar y decidir cada 5s
    if (now - lastSensorMs >= SENSOR_PERIOD_MS) {
        lastSensorMs = now;
        readSensors();

        // Verificar schedules (una vez por minuto)
        if (WiFi.status() == WL_CONNECTED) {
            time_t tnow = time(nullptr);
            int idx = -1;
            if (schedulesTick((uint32_t)tnow, idx)) {
                activeScheduleIdx = idx;
                Schedule s;
                if (schedulesGet(idx, s)) {
                    scheduleStartMs     = millis();
                    scheduleDurationSec = s.duration_sec;
                    Serial.printf("[SCH] disparado: #%d '%s' duracion=%ds\n", s.id, s.name, s.duration_sec);
                    // Reportar a Convex
                    postScheduleEvent(s.id, s.name, s.duration_sec);
                    lastSignal = 1;
                    applyValve(1, "schedule");
                }
            }
        }

        // Verificar si el schedule termino
        if (activeScheduleIdx >= 0) {
            uint32_t elapsed = (millis() - scheduleStartMs) / 1000;
            if (elapsed >= scheduleDurationSec) {
                Serial.println("[SCH] schedule terminado");
                activeScheduleIdx = -1;
            }
        }

        lastSignal = decideIrrigation();
        applyValve(lastSignal, lastSource);
        printDecision();
    }

    // 3) Polling de comandos cada 10s
    if (now - lastPollMs >= POLL_PERIOD_MS) {
        lastPollMs = now;
        int  sig; bool active; char src[16];
        if (getCommands(sig, active, src, sizeof(src))) {
            overrideActive   = active;
            overrideCommand  = sig;
            strncpy(overrideSource, src, sizeof(overrideSource) - 1);
            overrideSource[sizeof(overrideSource) - 1] = '\0';
        }
    }

    // 3.5) Sincronizar schedules desde Convex cada 30s
    if (now - lastSchedulesSync >= SCHEDULES_SYNC_MS) {
        lastSchedulesSync = now;
        syncSchedulesFromConvex();
    }

    // 3.7) Sincronizar device-config cada 60s (cambios de modo)
    if (now - lastConfigSync >= CONFIG_SYNC_MS) {
        lastConfigSync = now;
        if (WiFi.status() == WL_CONNECTED) {
            DeviceConfig cfg;
            if (getDeviceConfig(cfg) && cfg.simulation_mode != simulation_mode) {
                bool oldMode = simulation_mode;
                simulation_mode = cfg.simulation_mode;
                Serial.printf("[CFG] modo cambiado: %s -> %s\n",
                              oldMode ? "SIM" : "REAL",
                              simulation_mode ? "SIM" : "REAL");
                logAdd(LOG_INFO, "Modo cambiado",
                       simulation_mode ? "SIMULACION" : "REAL");
            }
        }
    }

    // 3.8) Enviar logs al backend cada 15s
    if (now - lastLogsSend >= LOGS_SEND_MS) {
        lastLogsSend = now;
        if (WiFi.status() == WL_CONNECTED && logsCount() > 0) {
            postDeviceLogs(20);
        }
    }

    // 4) Telemetría inteligente
    if (WiFi.status() == WL_CONNECTED) {
        bool signalChanged = (lastSignal != lastTxSignal);
        bool soilChanged   = (fabsf(lastFeatures.soil_moisture - lastTxSoil) > 2.0f);
        bool timeExpired   = (now - lastTxMs > 30000);

        if (signalChanged || soilChanged || timeExpired) {
            const char* ts = sensorsSimIsoUtc();
            if (postTelemetry(
                lastFeatures.soil_moisture, lastFeatures.air_temperature, lastFeatures.air_humidity,
                lastFeatures.hour_of_day, lastFeatures.month,
                lastSignal, lastSource, ts, NODE_ID, FIRMWARE_VERSION
            )) {
                lastTxMs     = now;
                lastTxSignal = lastSignal;
                lastTxSoil   = lastFeatures.soil_moisture;
            }
        }
    }

    // 5) Heartbeat cada 60s
    if (now - lastHeartbeat >= HEARTBEAT_MS) {
        lastHeartbeat = now;
        postHeartbeat(NODE_ID, FIRMWARE_VERSION, lastSignal, (now - bootMs) / 1000);
    }

    yield();
}
