// ============================================================================
//  secrets.h -- Credenciales REALES del ESP32 (gitignored)
// ============================================================================
//  Este archivo NO debe commitearse (esta en .gitignore).
//  Plantilla en secrets.h.example.
//
//  WiFi:     Note 14 / idiomas123
//  Backend:  Convex prod
//  Nodo:     ESP32_FISICO_01
// ============================================================================

#ifndef SECRETS_H
#define SECRETS_H

// --- WiFi ---
#define WIFI_SSID     "Note 14"
#define WIFI_PASSWORD "idiomas123"

// --- Backend Convex (produccion) ---
#define CONVEX_URL    "https://industrious-clownfish-507.convex.site"

// --- Identidad del nodo ---
#define NODE_ID       "ESP32_FISICO_01"

// --- Token (vacio por ahora) ---
#define CONVEX_API_KEY  ""

// --- Version del firmware ---
#define FIRMWARE_VERSION  "v1.0.0"

#endif // SECRETS_H
