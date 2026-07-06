// ============================================================================
//  secrets.h -- Credenciales del ESP32 fisico
// ============================================================================
//  Este archivo es para el ESP32 FISICO conectado por USB.
//  No es el mismo que /esp32/src/secrets.h (que es para Wokwi).
// ============================================================================

#ifndef SECRETS_H
#define SECRETS_H

// --- WiFi ---
// Red WiFi a la que se conecta el ESP32 fisico
#define WIFI_SSID     "ELIZABETH MARIA"
#define WIFI_PASSWORD "AZUCENA26"

// --- Endpoint del backend (Convex) ---
// MISMA URL que usa la simulacion de Wokwi
#define CONVEX_URL    "https://capable-tortoise-595.convex.site"

// --- Identidad del nodo (diferente del simulado) ---
#define NODE_ID       "ESP32_FISICO_01"

// --- Token (vacio por ahora) ---
#define CONVEX_API_KEY  ""

// --- Version del firmware ---
#define FIRMWARE_VERSION  "wokwi-fisico-v1"

#endif // SECRETS_H
