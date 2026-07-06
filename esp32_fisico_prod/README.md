# ESP32 físico — Build de PRODUCCIÓN

Firmware del ESP32-S3 apuntando al **deployment de producción** de Convex.

## Diferencias vs `esp32_fisico/`

| Campo | `esp32_fisico/` (dev) | `esp32_fisico_prod/` (este) |
|---|---|---|
| `CONVEX_URL` | `capable-tortoise-595.convex.site` (dev) | `industrious-clownfish-507.convex.site` (**prod**) |
| `FIRMWARE_VERSION` | `wokwi-fisico-v1` | `prod-v1.0.0` |
| Uso | Pruebas locales / Wokwi | **Parque en producción** |

El código fuente es idéntico — solo cambia `secrets.h`.

## URLs de la app desplegada

| Servicio | URL |
|---|---|
| UI (Vercel) | <https://parque-riego.vercel.app> |
| Convex cloud (WebSocket) | `https://industrious-clownfish-507.convex.cloud` |
| Convex site (HTTP — usa el ESP32) | `https://industrious-clownfish-507.convex.site` |

> El ESP32 habla con `*.convex.site`. El navegador habla con `vercel.app`. Vercel internamente usa `*.convex.cloud` para los datos reactivos.

## Compilar y flashear

```powershell
cd "E:\Code\Projects\pp-proyecto-riesgo-final\esp32_fisico_prod"
.\build.ps1                  # solo compilar
.\build.ps1 -Upload          # compilar + flashear (auto-detecta COM)
.\build.ps1 -Monitor         # compilar + flashear + abrir Serial Monitor
```

## Artefactos generados

Tras `./build.ps1`, los archivos quedan en `build/`:

- `build/staging.ino.elf` — para Wokwi / debug
- `build/staging.ino.bin` — para `esptool.py` o `arduino-cli upload`

## Verificar end-to-end tras flashear

```powershell
# 1. Health check del backend
curl "https://industrious-clownfish-507.convex.site/"

# 2. Ver el nodo
curl "https://industrious-clownfish-507.convex.site/device-config?node_id=ESP32_FISICO_01"

# 3. En el navegador, abrir el dashboard
start https://parque-riego.vercel.app
```

En ≤ 60 s deberías ver:
- El nodo aparece en la lista del dashboard
- En la tab **Live**: lecturas cada 5 s
- En la tab **Debug**: logs HTTP cada 15 s

## Cambiar de nodo o WiFi

Edita `src/secrets.h`:

```cpp
#define WIFI_SSID     "ParqueRiego_WiFi"
#define WIFI_PASSWORD "una-clave-segura"
#define CONVEX_URL    "https://industrious-clownfish-507.convex.site"
#define NODE_ID       "ESP32_ParqueCentral_01"
```

Y recompila.

## ¿Y si quiero que el ESP32 hable con Vercel en lugar de Convex?

**No se puede directamente** — Vercel responde HTML del dashboard. Si necesitás que el ESP32 pase por un dominio Vercel (por firewall corporativo, etc.), hay que crear API routes en `server/app/api/` que hagan proxy a Convex. Preguntame si lo necesitás.
