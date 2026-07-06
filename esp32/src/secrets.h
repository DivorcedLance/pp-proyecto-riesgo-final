// ============================================================================
//  secrets.h -- Credenciales (plantilla)
// ============================================================================
//  Si no existe, el sketch usa valores por defecto (compatibles con Wokwi).
//  En produccion, copiar `secrets.h.example` como `secrets.h` y rellenar.
// ============================================================================

#ifndef SECRETS_H
#define SECRETS_H

#ifndef WIFI_SSID
  #define WIFI_SSID     "Wokwi-GUEST"
#endif
#ifndef WIFI_PASSWORD
  #define WIFI_PASSWORD ""
#endif
#ifndef CONVEX_URL
#define CONVEX_URL "https://capable-tortoise-595.convex.site"
#endif
#ifndef NODE_ID
  #define NODE_ID       "ESP32_PARQUE_01"
#endif
#ifndef CONVEX_API_KEY
  #define CONVEX_API_KEY ""
#endif
#ifndef FIRMWARE_VERSION
  #define FIRMWARE_VERSION "wokwi-dt12-edge-v2"
#endif

#endif // SECRETS_H
