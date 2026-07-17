// ============================================================================
//  esp32_test2.ino -- Relé + Teclado 4x4 (super simple)
// ============================================================================
//  Teclado controla relé. LED parpadea solo cuando relé ON.
//  GPIO 8 = Relé (active-LOW)
//  GPIO 48 = LED integrado ESP32-S3
// ============================================================================

#include <Arduino.h>
#include <Keypad.h>

constexpr uint8_t PIN_RELAY = 8;
constexpr uint8_t PIN_LED   = 48;

constexpr uint8_t ROWS = 4;
constexpr uint8_t COLS = 4;

char keys[ROWS][COLS] = {
    {'1', '2', '3', 'A'},
    {'4', '5', '6', 'B'},
    {'7', '8', '9', 'C'},
    {'*', '0', '#', 'D'}
};

uint8_t rowPins[ROWS] = {7, 9, 10, 11};
uint8_t colPins[COLS] = {12, 13, 14, 15};

Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

bool relayOn = false;
bool ledState = false;
uint32_t lastBlinkMs = 0;

void printStatus() {
    Serial.println();
    Serial.println("============================");
    Serial.printf("  RELÉ: %s\n", relayOn ? "ON" : "OFF");
    Serial.printf("  LED:  %s\n", relayOn ? "PARPADEA" : "APAGADO");
    Serial.println("============================");
    Serial.println("  1 = ON   2 = OFF   3 = Toggle");
    Serial.println("============================");
    Serial.println();
}

void setRelay(bool on) {
    relayOn = on;
    digitalWrite(PIN_RELAY, on ? LOW : HIGH);
    Serial.printf("[RELÉ] → %s\n", on ? "ON" : "OFF");
    printStatus();
}

void setup() {
    Serial.begin(115200);
    delay(500);

    pinMode(PIN_RELAY, OUTPUT);
    pinMode(PIN_LED, OUTPUT);
    digitalWrite(PIN_RELAY, HIGH);
    digitalWrite(PIN_LED, LOW);

    Serial.println();
    Serial.println("================================");
    Serial.println("  ESP32 - RELÉ + TECLADO 4x4");
    Serial.println("  GPIO 8 = Relé");
    Serial.println("  GPIO 48 = LED");
    Serial.println("================================");
    Serial.println();

    printStatus();
}

void loop() {
    char key = keypad.getKey();

    if (key) {
        Serial.printf("[TECLA] '%c'\n", key);

        switch (key) {
            case '1':
                setRelay(true);
                break;
            case '2':
                setRelay(false);
                break;
            case '3':
                setRelay(!relayOn);
                break;
            default:
                Serial.printf("[TECLA] '%c' - sin función\n", key);
                break;
        }
    }

    if (relayOn) {
        uint32_t now = millis();
        if (now - lastBlinkMs >= 500) {
            lastBlinkMs = now;
            ledState = !ledState;
            digitalWrite(PIN_LED, ledState ? HIGH : LOW);
        }
    } else {
        digitalWrite(PIN_LED, LOW);
        ledState = false;
    }

    delay(10);
}