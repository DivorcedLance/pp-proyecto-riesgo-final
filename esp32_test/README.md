# ESP32 Test - ParqueRiego Connection Test

## Estructura

```
esp32_test/
├── src/
│   └── sketch.ino      # Firmware de test
├── build/              # Output de compilacion
├── build.ps1           # Script de build
└── README.md
```

## Build

```powershell
# Solo compilar
.\build.ps1

# Compilar + subir
.\build.ps1 -Upload

# Compilar + subir + monitor serial
.\build.ps1 -Monitor
```

## Funcionalidades

- **WiFi** conectado a "Note 14"
- **Backend Convex prod**: https://industrious-clownfish-507.convex.site
- **Poll /commands** cada 10s para recibir órdenes de la nube
- **Telemetry** cada 30s al backend
- **Heartbeat** cada 60s al backend
- **NTP** para hora correcta

## Control

### Desde Serial Monitor
| Comando | Descripción |
|---------|-------------|
| `help` | Muestra ayuda |
| `status` | Muestra estado completo |
| `valve on` | Abre la válvula (relé ON) |
| `valve off` | Cierra la válvula (relé OFF) |
| `relay test` | Test de clicking del relé |
| `read` | Lee sensores una vez |
| `telemetry` | Envía telemetry ahora |

### Desde la App
1. Ir a https://parque-riego.vercel.app
2. Ir a Debug → "Cambiar a SIMULACIÓN"
3. Esperar 60 segundos
4. Ir a Automatización → "ON 1h"
5. El relé debe activarse

## Pines

| GPIO | Función | Tipo |
|------|---------|------|
| 4 | HW-080 Soil AOUT | ADC |
| 5 | DHT22 DATA | Digital |
| 6 | HW-103 Rain DO | Digital (PULLUP) |
| 8 | Relé IN1 | Digital (active-LOW) |

## Qué verificar

1. **WiFi** - ¿Se conecta?
2. **DHT22** - ¿Lee temperatura/humedad?
3. **HW-080** - ¿El valor cambia al tocar con dedos húmedos?
4. **HW-103** - ¿Cambia de SECO a MOJADO?
5. **Relé** - ¿Hace click al enviar "valve on/off"?
6. **Backend** - ¿Aparece "Backend: OK" en status?
7. **App** - ¿El nodo aparece online?

## LED del Relé

- LED ON = relé cerrado (válvula abierta)
- LED OFF = relé abierto (válvula cerrada)
