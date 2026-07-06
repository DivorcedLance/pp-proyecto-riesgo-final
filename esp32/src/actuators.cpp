// ============================================================================
//  actuators.cpp
// ============================================================================

#include "actuators.h"

namespace {
    int currentValve = 0;
}

void actuatorsSetup() {
    pinMode(PIN_RELAY,  OUTPUT);
    pinMode(PIN_BUZZER, OUTPUT);
    pinMode(PIN_LED,    OUTPUT);
    digitalWrite(PIN_RELAY,  HIGH);  // rele apagado (active-low)
    digitalWrite(PIN_BUZZER, LOW);
    digitalWrite(PIN_LED,    LOW);
}

void actuatorsSetValve(int signal) {
    if (signal == currentValve) return;
    if (signal == 1) {
        digitalWrite(PIN_RELAY, LOW);    // active-low
        tone(PIN_BUZZER, 2000, 120);     // beep corto
    } else {
        digitalWrite(PIN_RELAY, HIGH);
    }
    currentValve = signal;
}

int actuatorsGetValve() {
    return currentValve;
}

void actuatorsBeepOk() {
    tone(PIN_BUZZER, 1500, 80);
}

void actuatorsBeepError() {
    tone(PIN_BUZZER, 500, 200);
    delay(220);
    tone(PIN_BUZZER, 500, 200);
}
