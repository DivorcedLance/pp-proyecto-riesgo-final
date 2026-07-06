// ============================================================================
//  secrets.h -- Credenciales del ESP32 fisico (BUILD DE PRODUCCION)
// ============================================================================
//  Este firmware apunta al deployment de PRODUCCION de Convex.
//  La UI esta desplegada en Vercel: https://parque-riego.vercel.app
//  El backend (Convex)         : https://industrious-clownfish-507.convex.cloud
//  HTTP actions para el ESP32  : https://industrious-clownfish-507.convex.site
//
//  El ESP32 habla con Convex (.convex.site), no con Vercel.
// ============================================================================

#ifndef SECRETS_H
#define SECRETS_H

// --- WiFi ---
// Red WiFi donde se instalara el ESP32 en el parque
#define WIFI_SSID     "ELIZABETH MARIA"
#define WIFI_PASSWORD "AZUCENA26"

// --- Endpoint del backend (Convex PRODUCCION) ---
#define CONVEX_URL    "https://industrious-clownfish-507.convex.site"

// --- Identidad del nodo (unico por dispositivo fisico) ---
#define NODE_ID       "ESP32_FISICO_01"

// --- Token (vacio por ahora) ---
#define CONVEX_API_KEY  ""

// --- Version del firmware (prod) ---
#define FIRMWARE_VERSION  "prod-v1.0.0"

#endif // SECRETS_H
