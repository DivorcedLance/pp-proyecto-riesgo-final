// ============================================================================
//  secrets.h -- Credenciales para Wokwi (SIMULACION, no commitear)
// ============================================================================
//  Wokwi usa la red WiFi-GUEST por defecto. NO usar las credenciales reales.
//  Backend de desarrollo de Convex (no prod).
// ============================================================================

#ifndef SECRETS_H
#define SECRETS_H

// --- WiFi (Wokwi usa WiFi-GUEST por defecto, no se usa en la simulacion) ---
#define WIFI_SSID     "Wokwi-GUEST"
#define WIFI_PASSWORD ""

// --- Backend Convex (DEV - simulacion) ---
// Para apuntar a prod, cambia a:
//   https://industrious-clownfish-507.convex.site
#define CONVEX_URL    "https://capable-tortoise-595.convex.site"

// --- Identidad del nodo (Wokwi usa ID distinto al fisico) ---
#define NODE_ID       "ESP32_WOKWI_01"

// --- Token (vacio por ahora) ---
#define CONVEX_API_KEY  ""

// --- Version del firmware (simulacion) ---
#define FIRMWARE_VERSION  "wokwi-v1"

#endif // SECRETS_H
