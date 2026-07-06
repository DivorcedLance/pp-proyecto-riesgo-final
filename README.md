# ParqueRiego Cono Sur — Edge AI Irrigation System

Sistema de **riego inteligente para parques urbanos** del Cono Sur de Lima, Perú, basado en **Edge AI** (modelo Decision Tree entrenado offline + inferencia en ESP32) con **backend reactivo** (Convex) y **frontend moderno** (Next.js 14).

## Tabla de contenidos
1. [Visión general](#visión-general)
2. [Arquitectura](#arquitectura)
3. [Stack y estructura](#stack-y-estructura)
4. [Componentes del hardware (BOM)](#componentes-del-hardware-bom)
5. [Conexiones del ESP32](#conexiones-del-esp32)
6. [Modelo Edge (IA)](#modelo-edge-ia)
7. [Backend Convex](#backend-convex)
8. [Frontend Next.js](#frontend-nextjs)
9. [Firmware ESP32 (modo dual)](#firmware-esp32-modo-dual)
10. [Instalación y uso](#instalación-y-uso)
11. [Endpoints HTTP](#endpoints-http)
12. [Licencia](#licencia)

---

## Visión general

ParqueRiego es un sistema end-to-end que automatiza el riego de parques públicos combinando:

- **IA en el borde (Edge AI)** — un Decision Tree de profundidad 12 (7 KB en C) corre dentro del ESP32 y decide en milisegundos si abrir la válvula, **sin necesidad de internet**.
- **Telemetría reactiva** — el ESP32 envía lecturas al backend cuando hay cambios significativos; el frontend se actualiza en tiempo real vía Convex subscriptions.
- **Control manual + schedules** — el operador puede forzar ON/OFF desde la UI o definir reglas recurrentes (cron-like).
- **Dos modos de operación** — el ESP32 puede arrancar con **sensores reales** o en **modo simulación** (toggle desde la UI) para demos sin hardware.

**Métricas clave del modelo**: 99.90% accuracy · 99.77% F1 · 7 KB en flash.

---

## Arquitectura

```
┌──────────────────────────┐         ┌──────────────────────┐         ┌─────────────────────┐
│  ESP32-S3 (Edge Device)  │ ──HTTP──▶│   Convex (BaaS)      │ ◀─sub───│   Next.js 14 (UI)   │
│  • DT depth=12 (7 KB)    │  POST    │   • /telemetry       │          │   • Dashboard       │
│  • Sensores (real/sim)   │  GET     │   • /state           │          │   • Tab Live        │
│  • NTP (hora, mes)       │  10 s    │   • /control         │          │   • Tab Automatiz.  │
│  • Schedules (NVS)       │          │   • /schedules       │          │   • Tab Debug       │
│  • Logs al backend       │          │   • /device-config   │          │   • Tab Historial   │
│  • Relé → Válvula        │          │   • /logs            │          │   • Light/Dark      │
└──────────────────────────┘         └──────────────────────┘          └─────────────────────┘
                                              ▲
                                              │  train offline
                                              │
                                  ┌──────────────────────┐
                                  │   data_mining/       │
                                  │   • Dataset sintético│  (FAO-56 + SENAMHI)
                                  │   • 29 modelos       │  (comparativa)
                                  │   • modelo_edge.h    │  (DT depth=12 → C)
                                  └──────────────────────┘
```

**Flujo de decisión (cada 5 s en el ESP32)**:
1. Lee sensores (suelo + lluvia + DHT22 o simulados)
2. Sincroniza hora con NTP
3. Aplica reglas de **override** (manual) o **schedules** (cron) si están activas
4. Si no, llama a `me_predict(features)` → 0/1
5. Publica telemetría si hay cambio significativo
6. Activa/desactiva el relé de la válvula

---

## Stack y estructura

| Capa | Tecnología | Carpeta |
|---|---|---|
| **Frontend + Backend API** | Next.js 14 (App Router, RSC) | `server/` |
| **BaaS** | Convex (reactive, type-safe) | `server/convex/` |
| **UI** | Tailwind CSS + shadcn-style + Recharts | `server/components/` |
| **Edge AI** | ESP32-S3 + Arduino + DT en C | `esp32_fisico/src/` |
| **Simulación online** | Wokwi | `esp32/` |
| **Simulación local** | Arduino sketch | `esp32_sim/` |
| **Data Mining** | Python + scikit-learn + Jupyter | `data_mining/` |

```
.
├── server/                      # Next.js 14 + Convex
│   ├── app/                     # Rutas (App Router)
│   │   ├── page.tsx             # Dashboard de nodos
│   │   ├── debug/page.tsx       # Vista global de logs
│   │   └── nodes/[id]/page.tsx  # Detalle: 4 tabs
│   ├── components/              # React (ThemeProvider, ThemeToggle, UI)
│   ├── convex/
│   │   ├── schema.ts            # Tablas: nodes, telemetry, events, schedules,
│   │   │                        #         commands, device_logs
│   │   ├── queries.ts           # 9 queries (getNodes, getDeviceConfig, etc.)
│   │   ├── mutations.ts         # 12 mutations (setCommand, setActiveSchedule, …)
│   │   └── http.ts              # 5 endpoints HTTP
│   └── package.json
│
├── data_mining/                 # Pipeline ML (offline)
│   ├── scripts/                 # generar, validar, EDA, entrenar, exportar
│   ├── datasets/                # parque_riego.csv (100k)
│   ├── models/                  # modelo_edge.pkl + modelo_edge.h
│   ├── reports/                 # 8 gráficos comparativos
│   ├── notebooks/               # Jupyter
│   ├── PROCEDIMIENTO.md         # Paso a paso detallado
│   └── SENSORES.md              # BOM y justificación
│
├── esp32/                       # Simulación Wokwi (intacto)
├── esp32_sim/                   # Simulación local (sin red)
├── esp32_fisico/                # Firmware del ESP32-S3 físico
│   ├── src/
│   │   ├── sketch.ino           # Loop principal v3 (modo dual)
│   │   ├── sensors_sim.h/.cpp   # Sensores simulados
│   │   ├── real_sensors.h/.cpp  # Sensores físicos
│   │   ├── connectivity.h/.cpp  # HTTP + logging
│   │   ├── device_logs.h/.cpp   # Buffer circular de logs
│   │   ├── schedules_store.h/.cpp # NVS persistence
│   │   └── secrets.h            # WiFi + Convex URL
│   ├── build.ps1                # Compilar / Flashear / Monitor
│   └── staging/                 # Generado por build.ps1
│
├── reference/pre-rework/        # Backup del proyecto previo (intacto)
├── docs/                        # Documentación histórica
└── .venv/                       # Python venv (no versionado)
```

---

## Componentes del hardware (BOM)

> **Sin pantalla LCD ni buzzer** — el sistema es 100% telegestionado desde la UI web.

| # | Componente | Cant | Función | Precio unit (USD) |
|---|---|---|---|---|
| 1 | **ESP32-S3 Dev Module** | 1 | MCU: lee sensores, corre el DT, controla relé | $8.00 |
| 2 | **Capacitive Soil Moisture v1.2 (HW-080)** | 1 | `soil_moisture` (0–100 %) — sin corrosión | $1.50 |
| 3 | **DHT22 (AM2302)** | 1 | `air_temperature` + `air_humidity` (OneWire) | $2.50 |
| 4 | **Sensor de lluvia (YL-83 / FC-37)** | 1 | `rain` digital — LOW cuando detecta agua | $1.00 |
| 5 | **Módulo relé 5V (1 canal, active-LOW)** | 1 | Conmuta la alimentación de la válvula | $1.00 |
| 6 | **Válvula solenoide 12V DC 1/2"** | 1 | Electroválvula de riego (normalmente cerrada) | $6.00 |
| 7 | **Fuente 12V DC 1A (mín.)** | 1 | Alimenta el relé y la válvula | $5.00 |
| 8 | **Protoboard + cables Dupont** | — | Conexiones | $3.00 |
| 9 | **Carcasa IP65** | 1 | Protección intemperie | $4.00 |
|   | **TOTAL** |   |   | **≈ $32** |

**Componentes que originalmente consideramos y se descartaron**:
- **LCD 16×2 I2C** ❌ — el operador usa la UI web; un LCD en campo es propenso a condensación y consume GPIO.
- **Buzzer** ❌ — alertas vía dashboard y logs en backend; un buzzer en intemperie se degrada.
- **RTC DS3231** ❌ — NTP da hora/mes gratis (más detalles en `data_mining/SENSORES.md`).
- **Pluviómetro** ❌ — la feature `rainfall_24h` se quitó del modelo (correlación marginal).
- **BH1750 / BME280 / anemómetro** ❌ — no aportaron en la EDA.

---

## Conexiones del ESP32

### Diagrama de bloques

```
                            ┌─────────────────┐
   ┌──────────────┐         │     DHT22       │ → air_temperature, air_humidity
   │   HW-080     │────────▶│   (OneWire)     │
   │ Soil Moisture│  AOUT   │  GPIO 5 + 3.3V  │
   │   v1.2       │  GPIO 4 └────────┬────────┘
   └──────────────┘                 │
                                    │     ┌──────────────────┐
   ┌──────────────┐                 │     │  NTP (pool.ntp)  │ → hour, month
   │  YL-83       │──── GPIO 6 ─────┤     │  via WiFi        │
   │ Rain Sensor  │  (digital)      │     └──────────────────┘
   └──────────────┘                 │
                                    ▼
                            ┌─────────────────┐         ┌──────────────────┐
                            │     ESP32-S3    │────────▶│  modelo_edge.h   │
                            │  • 4 MB flash   │         │   DT depth=12    │
                            │  • 512 KB RAM   │         │    7.0 KB        │
                            │  • WiFi         │         └──────────────────┘
                            └────┬────────┬───┘
                                 │        │
                                 │ GPIO 2 │ GPIO 8
                                 ▼        ▼
                          ┌──────────┐ ┌────────────────┐
                          │ (sin LED)│ │  Módulo Relé   │
                          │          │ │   (active-LOW) │
                          └──────────┘ └────────┬───────┘
                                               │ COM/NO
                                               ▼
                                      ┌────────────────┐
                                      │  Válvula       │
                                      │  Solenoide     │
                                      │  12V DC        │
                                      └────────────────┘
```

### Pinout completo

| Sensor / Actuador | Pin ESP32-S3 | Tipo | Notas |
|---|---|---|---|
| **HW-080 Soil Moisture** — AOUT | **GPIO 4** (ADC1_CH3) | ADC | 0–3.3V → calibrar 1.0V=húmedo, 3.0V=seco |
| **DHT22 DATA** | **GPIO 5** | OneWire | Resistor 10 kΩ pull-up a 3.3V |
| **YL-83 Rain Sensor** — DO | **GPIO 6** | Digital (input) | `INPUT_PULLUP`; LOW = lluvia |
| **Relé IN** | **GPIO 8** | Digital (output) | `LOW` activa el relé (active-LOW) |
| **LED status** | — | — | **Deshabilitado** (modo producción: LED apagado) |
| **LCD 16×2 I2C** | — | — | **No conectado** (gestión 100% web) |
| **Buzzer** | — | — | **No conectado** (alertas vía dashboard) |

### Esquema eléctrico (texto)

```
                3.3V ──┬─────────────────────┐
                       │                     │
                  ┌────┴────┐            ┌────┴────┐
                  │ DHT22   │            │  HW-080 │
                  │  VCC    │            │  VCC    │
                  │  (pin1) │            │  (pin1) │
                  └────┬────┘            └────┬────┘
                       │                     │
                  ┌────┴────┐                │ AOUT
                  │  DATA   │                │
                  │  (pin2) │                │
                  └────┬────┘                │
                       │                     │
                       │ 10 kΩ               │
                       ├─────► GPIO 5        │
                       │                     │
                GND ───┴─── GND ─────────────┴─── AOUT ──► GPIO 4

                YL-83 Rain:  VCC→3.3V, GND→GND, DO→GPIO 6 (input pullup)

                Relé módulo: VCC→5V, GND→GND, IN→GPIO 8
                  ├─ COM ──┐
                  └─ NO  ──┴──► +12V de la fuente
                              │
                              └────► Válvula solenoide (−)
                Válvula solenoide (+) ← +12V de la fuente

                Fuente 12V DC:
                  • +12V → relé (COM) y válvula (+)
                  • GND  → GND del relé y válvula (−)
```

### Alimentación

- **ESP32-S3**: 5V vía USB (desarrollo) o VIN (producción).
- **DHT22 + HW-080 + YL-83**: 3.3V desde el pin 3V3 del ESP32.
- **Relé (bobina)**: 5V desde el pin 5V del ESP32.
- **Válvula solenoide 12V**: desde una fuente externa de 12V DC (≥1A). El relé aísla galvánicamente el ESP32 de la carga inductiva.

**Importante**: el ESP32-S3 y la fuente 12V deben **compartir GND** (tierra común) para que el relé cierre el circuito de la válvula.

### Calibración del sensor de suelo

Ajustar las constantes en `esp32_fisico/src/real_sensors.cpp`:

```cpp
constexpr float SOIL_DRY_VOLTS  = 3.0f;   // aire       → 0%
constexpr float SOIL_WET_VOLTS  = 1.0f;   // sumergido  → 100%
```

Procedimiento:
1. Sensor al aire (seco) → medir voltaje en AOUT → `SOIL_DRY_VOLTS`
2. Sensor en agua (sumergido a la mitad) → medir voltaje → `SOIL_WET_VOLTS`
3. Actualizar las constantes y recompilar.

---

## Modelo Edge (IA)

### Features de entrada (5)

| # | Feature | Rango | Sensor / Fuente | Correlación con `should_irrigate` |
|---|---|---|---|---|
| 1 | `soil_moisture` | 0–100 % | HW-080 (ADC) | **−0.462** |
| 2 | `air_temperature` | 10–35 °C | DHT22 | +0.106 |
| 3 | `air_humidity` | 30–100 % | DHT22 | −0.082 |
| 4 | `hour_of_day` | 0–23 | NTP vía WiFi | +0.158 |
| 5 | `month` | 1–12 | NTP vía WiFi | −0.162 |

### Algoritmo seleccionado

**Decision Tree depth=12** (`data_mining/models/modelo_edge.pkl` → `modelo_edge.h`)

| Métrica | Valor |
|---|---|
| Accuracy (test) | **0.9990** |
| F1 (test) | **0.9977** |
| AUC | 0.999 |
| Tamaño en C (PROGMEM) | **7.0 KB** |
| % del presupuesto flash | 14% (de 50 KB) |
| Parity con sklearn | 100% (verificado en 2 000 muestras) |
| Latencia de inferencia | < 1 ms en ESP32 @ 240 MHz |

**Por qué DT y no XGBoost/RF**: XGBoost y Random Forest exceden 50 KB al exportar a C plano. El DT depth=12 cabe holgadamente, iguala el accuracy dentro del margen y es **explicable** (cada nodo es una regla if/else trazable).

### Uso en el firmware

```cpp
#include "modelo_edge.h"

float arr[5] = {
    features.soil_moisture,
    features.air_temperature,
    features.air_humidity,
    (float)features.hour_of_day,
    (float)features.month
};
int8_t should_irrigate = me_predict(arr);  // 0 = no regar, 1 = regar
```

Más detalles: `data_mining/PROCEDIMIENTO.md`, `data_mining/SENSORES.md`, `reports/`.

---

## Backend Convex

### Tablas (`server/convex/schema.ts`)

| Tabla | Propósito | Campos clave |
|---|---|---|
| `nodes` | Registro de dispositivos ESP32 | `node_id`, `firmware`, `last_seen`, `simulation_mode` |
| `telemetry` | Lecturas de sensores (alta frecuencia) | `soil_moisture`, `air_temperature`, `valve_decision`, `source` |
| `events` | Eventos de alto nivel | `type` (schedule_activated, override, error, etc.) |
| `commands` | Override manual vigente | `active`, `valve`, `until`, `reason` |
| `schedules` | Reglas de riego recurrentes | `triggers[]`, `active`, `duration_sec` |
| `device_logs` | Logs HTTP del dispositivo | `type` (request/response/error/info/warn), `message` |

### Queries (lectura, reactivas)

| Función | Args | Devuelve |
|---|---|---|
| `listNodes` | — | Todos los nodos |
| `getNode` | `node_id` | Un nodo |
| `getRecentTelemetry` | `node_id, limit` | Últimas N lecturas |
| `getActiveCommand` | `node_id` | Override vigente |
| `listSchedules` | `node_id` | Schedules del nodo |
| `listEventsByNode` | `node_id, limit` | Últimos N eventos |
| `getDeviceConfig` | `node_id` | Config leída por el ESP32 |
| `getDeviceLogs` | `node_id, limit` | Logs recientes del dispositivo |
| `truncateAll` / `truncateTableM` | — | Admin / dev |

### Mutations (escritura)

| Función | Efecto |
|---|---|
| `setCommand` / `clearCommand` | Activar/cancelar override manual |
| `createSchedule` / `updateSchedule` / `deleteSchedule` | CRUD de schedules |
| `setActiveSchedule` | Marca un schedule como activo (inserta evento) |
| `setSimulationMode` | Activa/desactiva modo simulación en un nodo |
| `insertTelemetry` | Recibe lectura del ESP32 |
| `insertTelemetryBatch` | Recibe batch de lecturas |
| `insertEvent` | Inserta evento de alto nivel |
| `insertDeviceLog` / `insertDeviceLogs` | Recibe logs del dispositivo |
| `updateNodeLastSeen` | Heartbeat |

### Endpoints HTTP (consumidos por ESP32)

| Método | Path | Body | Respuesta |
|---|---|---|---|
| `POST` | `/telemetry` | `{node_id, soil_moisture, air_temperature, air_humidity, valve_decision, source, hour, month}` | `{ok}` |
| `GET` | `/state?node_id=X` | — | `{telemetry[], command, schedules[], active_schedule_idx}` |
| `GET` | `/control?node_id=X` | — | `{valve, until, reason}` o `{valve: null}` |
| `GET` | `/schedules?node_id=X` | — | `{schedules[]}` |
| `GET` | `/device-config?node_id=X` | — | `{simulation_mode, firmware, last_seen, last_heartbeat}` |
| `POST` | `/logs` | `{node_id, logs: [{type, message, data, timestamp}]}` | `{ok, inserted}` |

---

## Frontend Next.js

### Rutas

- `/` — Dashboard de nodos: lista en cards, estado, último evento.
- `/nodes/[id]` — Detalle de un nodo, 4 tabs:
  - **Live**: lecturas en tiempo real, decisión actual, métricas (MOI, T, H).
  - **Automatización**: control manual (ON/OFF 1h/24h, cancelar) + CRUD de schedules con triggers.
  - **Debug**: info del dispositivo, toggle **REAL ↔ SIMULACIÓN**, **logs en vivo** (request/response/error con colores), control manual de válvula.
  - **Historial**: tabla de últimas 20 lecturas + listado completo de eventos.
- `/debug` — Vista global de logs y eventos.

### Modo claro / oscuro

- Toggle en la barra de navegación (sol/luna).
- Persistido en `localStorage` (`parque-riego-theme`).
- Implementado con **variables CSS** en `app/globals.css` (`.dark` y `.light`), sin degradados.

### Stack UI

- **Tailwind CSS** (sin `bg-gradient-*`, `backdrop-blur` ni `glow`).
- **shadcn-style** (Card, Button, Input, Label, Tabs, Switch).
- **Recharts** para gráficos.
- **Convex** para datos reactivos (`useQuery`, `useMutation`).

---

## Firmware ESP32 (modo dual)

### Archivos (`esp32_fisico/src/`)

| Archivo | Rol |
|---|---|
| `sketch.ino` | Loop principal, modo dual, decide vía `me_predict()` o override/schedule |
| `sensors_sim.h/.cpp` | Genera features aleatorias realistas (modo simulación) |
| `real_sensors.h/.cpp` | Lee ADC GPIO 4 (HW-080) + GPIO 6 (YL-83) + DHT22 GPIO 5 |
| `connectivity.h/.cpp` | HTTP GET/POST + logging automático |
| `device_logs.h/.cpp` | Buffer circular de 40 entradas |
| `schedules_store.h/.cpp` | Persistencia en NVS (namespace `schedules`) |
| `secrets.h` | WiFi + URL Convex + NODE_ID + firmware version |

### Modo dual

```cpp
// config.actual (descargado cada 60s de /device-config)
DeviceConfig cfg;
if (getDeviceConfig(cfg)) {
    simulation_mode = cfg.simulation_mode;
}

// Lectura (cada 5s)
EdgeFeatures features;
if (simulation_mode) {
    sensorsSimGetFeatures(features);   // números aleatorios realistas
} else {
    realSensorsGetFeatures(features);  // ADC + digital + DHT22
}
```

**Default**: `simulation_mode = false` (sensores reales). Toggle desde la UI tab **Debug**.

### Periodos

| Acción | Cada |
|---|---|
| Lectura de sensores | 5 s |
| Impresión en Serial | 1 s |
| Polling de `/control` (override) | 10 s |
| Sync de `/schedules` | 30 s |
| Sync de `/device-config` | 60 s |
| Heartbeat | 60 s |
| Envío de logs | 15 s |

### Telemetría inteligente

El ESP32 solo envía lectura a `/telemetry` si **cambia significativamente**:
- `signal` (decisión) cambió
- `soil_moisture` cambió > 2%
- pasaron > 60 s desde la última (heartbeat)

### Schedules en el ESP32

Al sincronizar desde Convex, cada `trigger` de un schedule se aplana en un **schedule ESP32 interno** con sus propios `trigger_min`, `duration_sec` y `days_mask`. Esto permite reglas complejas (ej. "Lun/Mié/Vie 6:00 y 18:00, 30 min cada una") que se ejecutan offline.

Persistencia en NVS:
- Namespace: `schedules`
- Keys: `data` (JSON con array de schedules) + `count`

---

## Instalación y uso

### 0. Requisitos

- **Node.js 18+** y **npm**
- **Python 3.10+** (para `data_mining/`)
- **arduino-cli** con soporte para ESP32 (`arduino-cli core install esp32:esp32`)
- Drivers USB: **CH340 / CP2102 / FTDI** según tu placa
- (Opcional) **Wokwi** para simulación online

### 1. Levantar el backend + frontend

```bash
cd server
npm install
npx convex dev               # primera vez: login + crear proyecto "parque-riego"
npm run dev                  # http://localhost:3000
```

Configurar en `server/.env.local`:
```
NEXT_PUBLIC_CONVEX_URL=https://capable-tortoise-595.convex.cloud
NEXT_PUBLIC_CONVEX_SITE_URL=https://capable-tortoise-595.convex.site
```

### 2. Compilar y simular el ESP32 (Wokwi)

```bash
cd esp32
.\build.ps1
# Luego abrir https://wokwi.com y cargar esp32/diagram.json
```

### 3. Compilar y flashear el ESP32 físico

```bash
cd esp32_fisico
.\build.ps1                  # solo compilar
.\build.ps1 -Upload          # compilar + flashear (auto-detecta puerto)
.\build.ps1 -Monitor         # compilar + flashear + abrir Serial Monitor
```

WiFi del ESP32 físico: `esp32_fisico/src/secrets.h` (por defecto `ELIZABETH MARIA` / `AZUCENA26`).

### 4. Modo simulación desde la UI

1. Abre `http://localhost:3000` → click en un nodo → tab **Debug**.
2. Click en **"Cambiar a SIMULACIÓN"** → el ESP32 lo aplicará en ≤ 60 s.
3. Los datos en la tab **Live** empezarán a variar aleatoriamente.
4. Para volver al modo real: click en **"Cambiar a REAL"**.

### 5. Pipeline de Data Mining (offline)

```bash
.venv\Scripts\Activate.ps1
python data_mining/scripts/generar_dataset.py --n 100000
python data_mining/scripts/validar_dataset.py
python data_mining/scripts/eda.py
python data_mining/scripts/entrenar_modelos.py
python data_mining/scripts/exportar_a_c.py
python data_mining/scripts/grafico_comparativa.py
```

El header `data_mining/models/modelo_edge.h` se copia a `esp32_fisico/src/` (o `esp32/src/`) para incluirse en el firmware.

---

## Endpoints HTTP

Ejemplos con `curl` apuntando al deployment de Convex (`SITE` URL):

### POST /telemetry
```bash
curl -X POST "$SITE/telemetry" \
  -H "Content-Type: application/json" \
  -d '{
    "node_id": "ESP32_FISICO_01",
    "soil_moisture": 35.2,
    "air_temperature": 22.1,
    "air_humidity": 65.0,
    "valve_decision": 1,
    "source": "edge_ai",
    "hour": 14,
    "month": 7
  }'
```

### GET /state?node_id=X
```bash
curl "$SITE/state?node_id=ESP32_FISICO_01"
```

### GET /control?node_id=X
```bash
curl "$SITE/control?node_id=ESP32_FISICO_01"
```

### GET /schedules?node_id=X
```bash
curl "$SITE/schedules?node_id=ESP32_FISICO_01"
```

### GET /device-config?node_id=X
```bash
curl "$SITE/device-config?node_id=ESP32_FISICO_01"
```

### POST /logs
```bash
curl -X POST "$SITE/logs" \
  -H "Content-Type: application/json" \
  -d '{
    "node_id": "ESP32_FISICO_01",
    "logs": [
      { "type": "info", "message": "boot ok", "timestamp": 1750000000 },
      { "type": "error", "message": "wifi timeout" }
    ]
  }'
```

---

## Licencia

MIT
