// ============================================================================
//  esp32_test.ino -- Test de conexiones físicas ParqueRiego
// ============================================================================
//  Objetivo: Verificar conexiones físicas + control desde la nube
//  - Lee sensores: GPIO 4 (soil), GPIO 5 (DHT22), GPIO 6 (rain)
//  - Controla relé: GPIO 8 (active-LOW)
//  - WiFi + Convex backend prod
//  - Comandos serial: "valve on", "valve off", "status", "help"
// ============================================================================

#include <Arduino.h>
#include <WiFi.h>
#include <time.h>
#include <DHT.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

// ============================================================================
//  CONFIGURACIÓN DE PINES
// ============================================================================
constexpr uint8_t PIN_SOIL_MOISTURE = 4;
constexpr uint8_t PIN_DHT          = 5;
constexpr uint8_t PIN_RAIN_SENSOR  = 6;
constexpr uint8_t PIN_RELAY        = 8;

// ============================================================================
//  WIFI + BACKEND (mismo que prod)
// ============================================================================
#define WIFI_SSID     "RedESP32"
#define WIFI_PASSWORD "proyectoriego32"
#define CONVEX_URL    "https://industrious-clownfish-507.convex.site"
#define NODE_ID       "ESP32_FISICO_01"
#define FIRMWARE_VERSION "test-v0.1.0"

// ============================================================================
//  CONSTANTES
// ============================================================================
constexpr float ADC_VREF       = 3.3f;
constexpr int   ADC_RESOLUTION = 4095;
constexpr float SOIL_DRY_VOLTS = 3.0f;
constexpr float SOIL_WET_VOLTS = 1.0f;

constexpr uint32_t HTTP_TIMEOUT_MS = 5000;
constexpr uint32_t PRINT_PERIOD_MS = 3000;
constexpr uint32_t SENSOR_PERIOD_MS = 1000;
constexpr uint32_t TELEMETRY_PERIOD_MS = 30000;
constexpr uint32_t HEARTBEAT_PERIOD_MS = 60000;
constexpr uint32_t COMMANDS_PERIOD_MS = 10000;

// ============================================================================
//  OBJETOS
// ============================================================================
DHT dht(PIN_DHT, DHT22);

// ============================================================================
//  ESTADO
// ============================================================================
static uint32_t bootMs = 0;
static uint32_t lastPrintMs = 0;
static uint32_t lastSensorMs = 0;
static uint32_t lastTelemetryMs = 0;
static uint32_t lastHeartbeatMs = 0;
static uint32_t lastCommandsMs = 0;
static uint32_t lastWifiReconnectMs = 0;
static bool valveOpen = false;
static bool backendEverOk = false;
static bool wifiWasConnected = false;

static float soilMoisture = 0.0f;
static float airTemp = 0.0f;
static float airHumidity = 0.0f;
static bool rainDetected = false;
static bool dhtOk = false;
static bool ntpOk = false;

// ============================================================================
//  HTTP HELPERS
// ============================================================================
bool httpPost(const char* path, const String& body) {
    if (WiFi.status() != WL_CONNECTED) return false;

    HTTPClient http;
    String url = String(CONVEX_URL) + path;
    http.begin(url);
    http.addHeader("Content-Type", "application/json");
    http.setTimeout(HTTP_TIMEOUT_MS);

    int code = http.POST(body);
    http.end();

    if (code == 200 || code == 201) {
        backendEverOk = true;
        return true;
    }
    Serial.printf("[HTTP] POST %s -> code=%d\n", path, code);
    return false;
}

bool httpGet(const char* path, String& response) {
    if (WiFi.status() != WL_CONNECTED) return false;

    HTTPClient http;
    String url = String(CONVEX_URL) + path;
    http.begin(url);
    http.setTimeout(HTTP_TIMEOUT_MS);

    int code = http.GET();
    response = (code > 0) ? http.getString() : "";
    http.end();

    if (code == 200) {
        backendEverOk = true;
        return true;
    }
    Serial.printf("[HTTP] GET %s -> code=%d\n", path, code);
    return false;
}

// ============================================================================
//  TELEMETRY Y HEARTBEAT
// ============================================================================
void sendTelemetry() {
    time_t tnow = time(nullptr);
    struct tm* t = gmtime(&tnow);
    int hour = 12, month = 1;
    if (tnow > 86400 && t) {
        hour = t->tm_hour - 5;
        if (hour < 0) hour += 24;
        month = t->tm_mon + 1;
    }

    char timestamp[32];
    if (tnow > 86400 && t) {
        snprintf(timestamp, sizeof(timestamp), "%04d-%02d-%02dT%02d:%02d:%02dZ",
            t->tm_year + 1900, t->tm_mon + 1, t->tm_mday,
            t->tm_hour, t->tm_min, t->tm_sec);
    } else {
        strcpy(timestamp, "1970-01-01T00:00:00Z");
    }

    StaticJsonDocument<512> doc;
    doc["node_id"] = NODE_ID;
    doc["soil_moisture"] = soilMoisture;
    doc["air_temperature"] = dhtOk ? airTemp : 0.0f;
    doc["air_humidity"] = dhtOk ? airHumidity : 0.0f;
    doc["hour_of_day"] = hour;
    doc["month"] = month;
    doc["valve_decision"] = valveOpen ? 1 : 0;
    doc["source"] = "test_firmware";
    doc["timestamp"] = timestamp;
    doc["firmware"] = FIRMWARE_VERSION;

    String body;
    serializeJson(doc, body);

    if (httpPost("/telemetry", body)) {
        Serial.printf("[TELEMETRY] sent (valve=%d, soil=%.1f%%)\n", valveOpen ? 1 : 0, soilMoisture);
    }
}

void sendHeartbeat() {
    StaticJsonDocument<256> doc;
    doc["node_id"] = NODE_ID;
    doc["source"] = "heartbeat";
    doc["firmware"] = FIRMWARE_VERSION;
    doc["valve_state"] = valveOpen ? 1 : 0;
    doc["uptime_s"] = (millis() - bootMs) / 1000;

    String body;
    serializeJson(doc, body);

    if (httpPost("/heartbeat", body)) {
        Serial.printf("[HEARTBEAT] sent (uptime=%lus)\n", (millis() - bootMs) / 1000);
    }
}

void pollCommands() {
    String resp;
    String path = "/commands?node_id=" + String(NODE_ID);
    if (!httpGet(path.c_str(), resp)) return;

    StaticJsonDocument<512> doc;
    if (deserializeJson(doc, resp) != DeserializationError::Ok) {
        Serial.println("[COMMANDS] JSON invalido");
        return;
    }

    bool active = doc["active"] | false;
    if (active) {
        int cmd = doc["command"] | 0;
        const char* src = doc["source"] | "cloud";

        Serial.printf("[COMMAND] from=%s cmd=%d\n", src, cmd);

        if (cmd == 1) {
            setValve(true);
        } else {
            setValve(false);
        }
    }
}

// ============================================================================
//  CONTROL DEL RELÉ
// ============================================================================
void setValve(bool on) {
    if (on) {
        digitalWrite(PIN_RELAY, LOW);
        valveOpen = true;
        Serial.printf("[VALVE] -> ABIERTA (GPIO %d=LOW)\n", PIN_RELAY);
    } else {
        digitalWrite(PIN_RELAY, HIGH);
        valveOpen = false;
        Serial.printf("[VALVE] -> CERRADA (GPIO %d=HIGH)\n", PIN_RELAY);
    }
}

// ============================================================================
//  LEER SENSORES
// ============================================================================
void readSensors() {
    int raw = analogRead(PIN_SOIL_MOISTURE);
    float volts = (raw / (float)ADC_RESOLUTION) * ADC_VREF;
    soilMoisture = 100.0f * (SOIL_DRY_VOLTS - volts) / (SOIL_DRY_VOLTS - SOIL_WET_VOLTS);
    soilMoisture = constrain(soilMoisture, 0.0f, 100.0f);

    rainDetected = (digitalRead(PIN_RAIN_SENSOR) == LOW);

    float t = dht.readTemperature();
    float h = dht.readHumidity();
    if (!isnan(t) && !isnan(h)) {
        airTemp = t;
        airHumidity = h;
        dhtOk = true;
    } else {
        dhtOk = false;
    }
}

// ============================================================================
//  WIFI RECONNECTION
// ============================================================================
void ensureWifiConnected() {
    uint32_t now = millis();

    if (WiFi.status() == WL_CONNECTED) {
        if (!wifiWasConnected) {
            Serial.printf("[WiFi] RECONNECTED - IP=%s RSSI=%d dBm\n",
                WiFi.localIP().toString().c_str(), (int)WiFi.RSSI());
            wifiWasConnected = true;

            configTime(0, 0, "pool.ntp.org", "time.nist.gov");
            delay(1500);
            if (time(nullptr) > 86400) {
                ntpOk = true;
                Serial.println("[NTP] OK");
            }

            sendHeartbeat();
        }
        return;
    }

    if (wifiWasConnected) {
        Serial.println("[WiFi] Conexion perdida. Reintentando...");
        wifiWasConnected = false;
    }

    if (now - lastWifiReconnectMs < 5000) return;
    lastWifiReconnectMs = now;

    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    uint8_t attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 20) {
        delay(500);
        Serial.print(".");
        attempts++;
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("\n[WiFi] OK - IP=%s RSSI=%d dBm\n",
            WiFi.localIP().toString().c_str(), (int)WiFi.RSSI());
        wifiWasConnected = true;

        configTime(0, 0, "pool.ntp.org", "time.nist.gov");
        delay(1500);
        if (time(nullptr) > 86400) {
            ntpOk = true;
            Serial.println("[NTP] OK");
        }

        sendHeartbeat();
    } else {
        Serial.println("\n[WiFi] Reintento fallido. Otro intento en 5s...");
    }
}

// ============================================================================
//  HELP
// ============================================================================
void printHelp() {
    Serial.println();
    Serial.println("=== COMANDOS DISPONIBLES ===");
    Serial.println("  valve on    - Abre válvula (relé ON)");
    Serial.println("  valve off   - Cierra válvula (relé OFF)");
    Serial.println("  status      - Muestra estado");
    Serial.println("  relay test  - Test relé (click)");
    Serial.println("  read        - Lee sensores");
    Serial.println("  telemetry   - Envía telemetry ahora");
    Serial.println("  help        - Esta ayuda");
    Serial.println();
}

// ============================================================================
//  STATUS
// ============================================================================
void printStatus() {
    int rawSoil = analogRead(PIN_SOIL_MOISTURE);
    float voltsSoil = (rawSoil / (float)ADC_RESOLUTION) * ADC_VREF;
    int rainDigital = digitalRead(PIN_RAIN_SENSOR);

    Serial.println();
    Serial.println("============================================================");
    Serial.println("            ESP32 TEST - ESTADO COMPLETO                   ");
    Serial.println("============================================================");

    Serial.println();
    Serial.println("[WI-FI]");
    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("  Estado:       CONECTADO\n");
        Serial.printf("  SSID:         %s\n", WiFi.SSID().c_str());
        Serial.printf("  IP:           %s\n", WiFi.localIP().toString().c_str());
        Serial.printf("  RSSI:         %d dBm (%s)\n",
            (int)WiFi.RSSI(),
            WiFi.RSSI() > -50 ? "Excelente" :
            WiFi.RSSI() > -60 ? "Muy bueno" :
            WiFi.RSSI() > -70 ? "Bueno" :
            WiFi.RSSI() > -80 ? "Regular" : "Debil");
        Serial.printf("  Backend:      %s\n", backendEverOk ? "OK" : "NO CONECTADO");
    } else {
        Serial.printf("  Estado:       RECONECTANDO...\n");
    }

    Serial.println();
    Serial.println("[NTP / HORA]");
    time_t tnow = time(nullptr);
    if (tnow > 86400) {
        struct tm* t = gmtime(&tnow);
        int limaHour = t->tm_hour - 5;
        if (limaHour < 0) limaHour += 24;
        Serial.printf("  Hora Lima:   %02d:%02d:%02d\n", limaHour, t->tm_min, t->tm_sec);
        Serial.printf("  Hora UTC:    %02d:%02d:%02d\n", t->tm_hour, t->tm_min, t->tm_sec);
        Serial.printf("  Fecha:       %04d-%02d-%02d\n", t->tm_year + 1900, t->tm_mon + 1, t->tm_mday);
    } else {
        Serial.printf("  Estado:      NO SINCRONIZADA\n");
    }

    Serial.println();
    Serial.println("============================================================");
    Serial.println("                    SENSORES                               ");
    Serial.println("============================================================");

    Serial.println();
    Serial.println("[SENSOR SUELO] HW-080 (Fork capacitivo)");
    Serial.printf("  GPIO:         %d (ADC)\n", PIN_SOIL_MOISTURE);
    Serial.printf("  Raw ADC:      %d / %d\n", rawSoil, ADC_RESOLUTION);
    Serial.printf("  Voltaje:      %.3f V\n", voltsSoil);
    Serial.printf("  Humedad:      %.1f %%\n", soilMoisture);
    Serial.printf("  Estado:       %s\n",
        soilMoisture < 20 ? "MUY SECO - Regar ASAP" :
        soilMoisture < 40 ? "SECO" :
        soilMoisture < 60 ? "HUMEDO" :
        soilMoisture < 80 ? "MUY HUMEDO" : "SATURADO");
    Serial.printf("  Calibracion:  Seco=%.1fV  Mojado=%.1fV\n", SOIL_DRY_VOLTS, SOIL_WET_VOLTS);

    Serial.println();
    Serial.println("[SENSOR LLUVIA] HW-103 (Placa comparador LM393)");
    Serial.printf("  GPIO:         %d (Digital PULLUP)\n", PIN_RAIN_SENSOR);
    Serial.printf("  Raw Digital:  %d\n", rainDigital);
    Serial.printf("  Estado:       %s\n", rainDigital == LOW ? "MOJADO (detectado)" : "SECO (sin lluvia)");
    Serial.printf("  LED D0:       %s\n", rainDigital == LOW ? "APAGADO" : "ENCENDIDO");

    Serial.println();
    Serial.println("[SENSOR AIRE] DHT22 (AM2302)");
    Serial.printf("  GPIO:         %d (Digital)\n", PIN_DHT);
    if (dhtOk) {
        Serial.printf("  Temperatura:  %.1f C\n", airTemp);
        Serial.printf("  Humedad:      %.1f %%\n", airHumidity);
        Serial.printf("  Sens. calor:  %s\n",
            airTemp > 30 ? "ALTO - Hace calor" :
            airTemp > 25 ? "Moderado" :
            airTemp > 15 ? "Comodo" : "Bajo");
    } else {
        Serial.printf("  Estado:       NO CONECTADO O ERROR\n");
    }

    Serial.println();
    Serial.println("============================================================");
    Serial.println("                    ACTUADOR                              ");
    Serial.println("============================================================");
    Serial.println();
    Serial.println("[RELE] Songle SRD-05VDC (2 canales)");
    Serial.printf("  GPIO:         %d (Active-LOW)\n", PIN_RELAY);
    Serial.printf("  Canal usado:  1 (valvula)\n");
    Serial.printf("  Senal GPIO:   %s\n", digitalRead(PIN_RELAY) == LOW ? "LOW (activo)" : "HIGH (inactivo)");
    Serial.printf("  Estado valvula: %s\n", valveOpen ? "ABIERTA (regando)" : "CERRADA (sin regar)");
    Serial.printf("  LED rele:     %s\n", valveOpen ? "ENCENDIDO" : "APAGADO");
    Serial.printf("  Fuente:       %s\n",
        valveOpen ? "override/schedule/cloud" : "Ninguna (apagado)");

    Serial.println();
    Serial.println("[UPTIME]");
    uint32_t uptimeMs = millis() - bootMs;
    uint32_t uptimeSec = uptimeMs / 1000;
    uint32_t uptimeMin = uptimeSec / 60;
    uint32_t uptimeHour = uptimeMin / 60;
    Serial.printf("  Total:        %lu ms\n", uptimeMs);
    Serial.printf("  Formato:      %luh %lum %lus\n",
        uptimeHour, uptimeMin % 60, uptimeSec % 60);

    Serial.println();
    Serial.println("============================================================");
}

// ============================================================================
//  COMANDOS SERIAL
// ============================================================================
void checkSerialCommands() {
    static char buf[64];
    static uint8_t idx = 0;

    while (Serial.available()) {
        char c = Serial.read();
        if (c == '\n' || c == '\r') {
            if (idx > 0) {
                buf[idx] = '\0';

                if (strcmp(buf, "help") == 0) printHelp();
                else if (strcmp(buf, "status") == 0) printStatus();
                else if (strcmp(buf, "valve on") == 0) setValve(true);
                else if (strcmp(buf, "valve off") == 0) setValve(false);
                else if (strcmp(buf, "relay test") == 0) {
                    Serial.println("[RELAY] Test...");
                    setValve(true); delay(500);
                    setValve(false); delay(500);
                    setValve(true);
                    Serial.println("[RELAY] Test OK");
                }
                else if (strcmp(buf, "read") == 0) {
                    readSensors();
                    int rawSoil = analogRead(PIN_SOIL_MOISTURE);
                    float voltsSoil = (rawSoil / (float)ADC_RESOLUTION) * ADC_VREF;
                    int rainDigital = digitalRead(PIN_RAIN_SENSOR);

                    Serial.println();
                    Serial.println("============================================================");
                    Serial.println("                   LECTURA DE SENSORES                     ");
                    Serial.println("============================================================");
                    Serial.println();
                    Serial.printf("[HW-080] Suelo (GPIO %d)\n", PIN_SOIL_MOISTURE);
                    Serial.printf("  ADC raw:     %d / %d\n", rawSoil, ADC_RESOLUTION);
                    Serial.printf("  Voltaje:     %.3f V\n", voltsSoil);
                    Serial.printf("  Humedad:     %.1f %%\n", soilMoisture);
                    Serial.printf("  Estado:      %s\n",
                        soilMoisture < 20 ? "MUY SECO" :
                        soilMoisture < 40 ? "SECO" :
                        soilMoisture < 60 ? "HUMEDO" :
                        soilMoisture < 80 ? "MUY HUMEDO" : "SATURADO");
                    Serial.println();
                    Serial.printf("[HW-103] Lluvia (GPIO %d)\n", PIN_RAIN_SENSOR);
                    Serial.printf("  Digital:     %d (%s)\n", rainDigital, rainDigital == LOW ? "MOJADO" : "SECO");
                    Serial.printf("  Lluvia:      %s\n", rainDetected ? "DETECTADA" : "NO");
                    Serial.println();
                    Serial.printf("[DHT22] Aire (GPIO %d)\n", PIN_DHT);
                    if (dhtOk) {
                        Serial.printf("  Temperatura: %.1f C\n", airTemp);
                        Serial.printf("  Humedad:     %.1f %%\n", airHumidity);
                    } else {
                        Serial.printf("  Error:       NO CONECTADO\n");
                    }
                    Serial.println();
                    Serial.println("============================================================");
                }
                else if (strcmp(buf, "telemetry") == 0) {
                    sendTelemetry();
                }
                else {
                    Serial.printf("[?] '%s' - usa 'help'\n", buf);
                }
            }
            idx = 0;
        } else if (c >= 32 && c < 127) {
            if (idx < sizeof(buf) - 1) buf[idx++] = c;
        }
    }
}

// ============================================================================
//  SETUP
// ============================================================================
void setup() {
    Serial.begin(115200);
    delay(500);
    bootMs = millis();

    Serial.println();
    Serial.println("##############################################################");
    Serial.println("#         ESP32 TEST - ParqueRiego Connection Test           #");
    Serial.println("#         Backend: Convex PROD                                #");
    Serial.println("#                                                            #");
    Serial.println("#  Pines:                                                    #");
    Serial.println("#    GPIO 4 - HW-080 Soil (AOUT)     ADC                     #");
    Serial.println("#    GPIO 5 - DHT22 (DATA)           Digital                 #");
    Serial.println("#    GPIO 6 - HW-103 Rain (DO)       Digital PULLUP          #");
    Serial.println("#    GPIO 8 - Relé IN1              Digital (active-LOW)  #");
    Serial.println("##############################################################");

    pinMode(PIN_SOIL_MOISTURE, INPUT);
    pinMode(PIN_RAIN_SENSOR, INPUT_PULLUP);
    pinMode(PIN_RELAY, OUTPUT);
    digitalWrite(PIN_RELAY, HIGH);

    analogReadResolution(12);
    dht.begin();

    Serial.printf("\n[WiFi] Conectando a '%s'...\n", WIFI_SSID);
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    uint8_t tries = 0;
    while (WiFi.status() != WL_CONNECTED && tries < 30) {
        delay(500);
        Serial.print(".");
        tries++;
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("[WiFi] OK - IP=%s RSSI=%d dBm\n",
            WiFi.localIP().toString().c_str(), (int)WiFi.RSSI());
        wifiWasConnected = true;

        configTime(0, 0, "pool.ntp.org", "time.nist.gov");
        Serial.println("[NTP] Sincronizando...");
        delay(1500);

        if (time(nullptr) > 86400) {
            ntpOk = true;
            Serial.println("[NTP] OK");
        } else {
            Serial.println("[NTP] Timeout - se reintentara luego");
        }

        Serial.printf("[CONVEX] Backend: %s\n", CONVEX_URL);
        Serial.printf("[NODE] ID: %s\n", NODE_ID);

        sendHeartbeat();
    } else {
        Serial.println("[WiFi] FAIL - El sistema intentara reconectarse automaticamente");
        wifiWasConnected = false;
    }

    readSensors();
    Serial.println();
    Serial.println("[READY] Test activo. Usa 'help' para comandos.");
    Serial.println("[READY] Tambien puedes controlar desde la app: https://parque-riego.vercel.app\n");

    printStatus();
}

// ============================================================================
//  LOOP
// ============================================================================
void loop() {
    uint32_t now = millis();

    checkSerialCommands();

    ensureWifiConnected();

    if (now - lastSensorMs >= SENSOR_PERIOD_MS) {
        lastSensorMs = now;
        readSensors();
    }

    if (WiFi.status() == WL_CONNECTED) {
        if (now - lastCommandsMs >= COMMANDS_PERIOD_MS) {
            lastCommandsMs = now;
            pollCommands();
        }

        if (now - lastTelemetryMs >= TELEMETRY_PERIOD_MS) {
            lastTelemetryMs = now;
            sendTelemetry();
        }

        if (now - lastHeartbeatMs >= HEARTBEAT_PERIOD_MS) {
            lastHeartbeatMs = now;
            sendHeartbeat();
        }
    }

    if (now - lastPrintMs >= PRINT_PERIOD_MS) {
        lastPrintMs = now;

        time_t tnow = time(nullptr);
        struct tm* t = gmtime(&tnow);
        int limaHour = t->tm_hour - 5;
        if (limaHour < 0) limaHour += 24;

        Serial.println();
        Serial.println("--- MONITOR ---");
        Serial.printf("WiFi:      %s (%ddBm)\n",
            WiFi.status() == WL_CONNECTED ? "OK" : "OFF",
            WiFi.status() == WL_CONNECTED ? (int)WiFi.RSSI() : 0);
        Serial.printf("Hora:      %02d:%02d:%02d\n", limaHour, t->tm_min, t->tm_sec);
        Serial.printf("Suelo:     %.1f%% (%s)\n",
            soilMoisture,
            soilMoisture < 20 ? "MUY SECO" :
            soilMoisture < 40 ? "SECO" :
            soilMoisture < 60 ? "HUMEDO" :
            soilMoisture < 80 ? "MUY HUMEDO" : "SATURADO");
        Serial.printf("Lluvia:    %s\n", rainDetected ? "MOJADO" : "SECO");
        if (dhtOk) {
            Serial.printf("Temp:      %.1f C\n", airTemp);
            Serial.printf("Humedad:   %.1f %%\n", airHumidity);
        } else {
            Serial.printf("DHT22:     NO CONECTADO\n");
        }
        Serial.printf("Valvula:   %s\n", valveOpen ? "ABIERTA" : "CERRADA");
        Serial.printf("Uptime:    %lus\n", (now - bootMs) / 1000);
    }

    delay(10);
}
