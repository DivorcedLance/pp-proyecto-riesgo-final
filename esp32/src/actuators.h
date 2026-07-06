// ============================================================================
//  actuators.h -- Control de actuadores (rele + LED + buzzer)
// ============================================================================

#ifndef ACTUATORS_H
#define ACTUATORS_H

#include <Arduino.h>

// --- Pines ---
constexpr uint8_t PIN_RELAY   = 26;    // IN del modulo rele (active-low)
constexpr uint8_t PIN_BUZZER  = 25;    // Buzzer (PWM)
constexpr uint8_t PIN_LED     = 2;     // LED onboard (status)

// --- Funciones ---
void actuatorsSetup();
void actuatorsSetValve(int signal);   // 0 = OFF, 1 = ON
int  actuatorsGetValve();            // estado actual

// Pitidos de estado
void actuatorsBeepOk();
void actuatorsBeepError();

#endif // ACTUATORS_H
