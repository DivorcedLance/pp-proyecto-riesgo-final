# ESP32 Test2 - ParqueRiego c/Teclado 4x4 Matricial

## Estructura

```
esp32_test2/
├── src/
│   └── sketch.ino      # Firmware con teclado 4x4
├── build/              # Output de compilacion
├── staging/            # Archivos staging
├── build.ps1           # Script de build
└── README.md
```

## Build

```powershell
# Solo compilar
.\build.ps1

# Compilar + subir
.\build.ps1 -Upload

# Compilar + subir + serial monitor
.\build.ps1 -Monitor
```

## Funcionalidades

- **Teclado 4x4 matricial**: Control local SIN WiFi
- **WiFi** conectado a "RedESP32"
- **Backend Convex prod**: https://industrious-clownfish-507.convex.site
- **Poll /commands** cada 10s para recibir órdenes de la nube
- **Telemetry** cada 30s al backend
- **Heartbeat** cada 60s al backend
- **NTP** para hora correcta

## Teclado 4x4 Matricial (HX543)

### Conexión del teclado

El teclado tiene 8 pines (conector HX543):
- Pines 1-4: Filas (R1-R4) → INPUT_PULLUP
- Pines 5-8: Columnas (C1-C4) → OUTPUT

### Asignación de pines GPIO

```
Teclado 4x4          ESP32-S3
─────────────         ────────
R1 (pin 1)  ────────→ GPIO 7
R2 (pin 2)  ────────→ GPIO 9
R3 (pin 3)  ────────→ GPIO 10
R4 (pin 4)  ────────→ GPIO 11
C1 (pin 5)  ────────→ GPIO 12
C2 (pin 6)  ────────→ GPIO 13
C3 (pin 7)  ────────→ GPIO 14
C4 (pin 8)  ────────→ GPIO 15
```

### Mapeo de teclas

```
┌─────┬─────┬─────┬─────┐
│  1  │  2  │  3  │  A  │  → 1=VALVE ON, 2=VALVE OFF, 3=STATUS, A=READ
├─────┼─────┼─────┼─────┤
│  4  │  5  │  6  │  B  │  → 4=RELAY TEST, 5=WIFI, 6=HELP, B=TELEMETRY
├─────┼─────┼─────┼─────┤
│  7  │  8  │  9  │  C  │  → 7=READ, 8=STATUS, 9=TOGGLE, C=Reservado
├─────┼─────┼─────┼─────┤
│  *  │  0  │  #  │  D  │  → *, 0, #, D = Reservado
└─────┴─────┴─────┴─────┘
```

### Funciones por tecla

| Tecla | Función | Descripción |
|-------|---------|-------------|
| 1 | VALVE ON | Abre válvula (relé ON) |
| 2 | VALVE OFF | Cierra válvula (relé OFF) |
| 3 | STATUS | Muestra estado completo |
| A | READ | Lee sensores una vez |
| 4 | RELAY TEST | Test de clicking del relé |
| 5 | WIFI | Fuerza reconexión WiFi |
| 6 | HELP | Muestra ayuda |
| B | TELEMETRY | Envía telemetry (requiere WiFi) |
| 7 | READ (extra) | Lee sensores |
| 8 | STATUS (extra) | Muestra estado |
| 9 | TOGGLE | Alterna válvula (ON↔OFF) |
| C, D, *, 0, # | Reservado | Sin función asignada |

## Control

### Desde Teclado Físico
- Presionar `1` → Abre válvula
- Presionar `2` → Cierra válvula
- Presionar `3` → Muestra estado completo
- Presionar `A` → Lee sensores
- Presionar `B` → Envía telemetry (requiere WiFi)
- Presionar `4` → Test de clicking del relé
- Presionar `5` → Fuerza reconexión WiFi
- Presionar `6` → Muestra ayuda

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
| 7 | Teclado R1 (Fila 1) | Digital (OUTPUT) |
| 8 | Relé IN1 | Digital (active-LOW) |
| 9 | Teclado R2 (Fila 2) | Digital (OUTPUT) |
| 10 | Teclado R3 (Fila 3) | Digital (OUTPUT) |
| 11 | Teclado R4 (Fila 4) | Digital (OUTPUT) |
| 12 | Teclado C1 (Columna 1) | Digital (PULLUP) |
| 13 | Teclado C2 (Columna 2) | Digital (PULLUP) |
| 14 | Teclado C3 (Columna 3) | Digital (PULLUP) |
| 15 | Teclado C4 (Columna 4) | Digital (PULLUP) |

## Diferencia con esp32_test

- **esp32_test**: Solo control por WiFi/serial (9 botones individuales)
- **esp32_test2**: Control local por teclado 4x4 matricial (16 teclas) + WiFi/serial

## Ventaja Principal

El sistema funciona **SIN WiFi** usando el teclado. Puedes:
- Abrir/cerrar la válvula manualmente
- Ver el estado de los sensores
- Hacer test del relé

Todo esto sin necesidad de conexión a internet.

## Cableado del Teclado 4x4

```
Teclado 4x4 (conector HX543 de 8 pines):
┌─────────────────────────────────────┐
│  Pin 1 (R1)  → GPIO 7              │
│  Pin 2 (R2)  → GPIO 9              │
│  Pin 3 (R3)  → GPIO 10             │
│  Pin 4 (R4)  → GPIO 11             │
│  Pin 5 (C1)  → GPIO 12             │
│  Pin 6 (C2)  → GPIO 13             │
│  Pin 7 (C3)  → GPIO 14             │
│  Pin 8 (C4)  → GPIO 15             │
└─────────────────────────────────────┘

NO se requieren resistencias externas.
Filas son OUTPUT, Columnas son INPUT_PULLUP.
```

## LED del Relé

- LED ON = relé cerrado (válvula abierta)
- LED OFF = relé abierto (válvula cerrada)

## Instalar Librería Keypad

```powershell
arduino-cli lib install "Keypad"
```