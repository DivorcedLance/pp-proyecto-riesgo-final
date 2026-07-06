# Arquitectura — ParqueRiego Cono Sur

## Vista general

```
┌──────────────────────────┐         ┌──────────────────────┐         ┌─────────────────────┐
│  ESP32-S3 (Edge Device)  │ ──HTTP──▶│   Convex (BaaS)      │ ◀─sub───│   Next.js 14 (UI)   │
│  • DT depth=12 (7 KB)    │  POST    │   • /telemetry       │          │   • Dashboard       │
│  • Sensores (real/sim)   │  GET     │   • /commands        │          │   • Tab Live        │
│  • NTP (hora, mes)       │  10 s    │   • /schedules       │          │   • Tab Automatiz.  │
│  • Schedules (NVS)       │          │   • /schedule-event  │          │   • Tab Debug       │
│  • Logs al backend       │          │   • /device-config   │          │   • Tab Historial   │
│  • Relé → Válvula        │          │   • /logs            │          │   • Light/Dark      │
└──────────────────────────┘         └──────────────────────┘          └─────────────────────┘
            ▲                                   ▲
            │                                   │
            │                          ┌────────┴────────┐
            │                          │  Navegador      │
            │                          │  (operador)     │
            │                          └─────────────────┘
            │                                   ▲
            │                          ┌────────┴────────┐
            └──────── NTP + WiFi ──────│  Vercel         │
                                       │  (Next.js)      │
                                       └─────────────────┘
```

## Componentes

### Edge (ESP32)

- **MCU**: ESP32-S3 Dev Module (4 MB flash, 512 KB RAM, WiFi).
- **Sensores**: HW-080 (humedad suelo), DHT22 (temp + humedad aire), YL-83 (lluvia).
- **Actuador**: módulo relé 5V → electroválvula 12V DC.
- **IA**: Decision Tree depth=12 exportado a C, 7 KB en PROGMEM.
- **Persistencia**: NVS (Non-Volatile Storage) para schedules.
- **Comunicación**: HTTP contra Convex cada 5–60 s.

### Backend (Convex)

- **BaaS reactivo**: 6 tablas, 16 mutations, 12 queries, 9 HTTP actions.
- **Subscriptions en tiempo real**: el frontend recibe updates vía WebSocket sin polling.
- **HTTP actions**: el ESP32 usa HTTPS contra `*.convex.site`.
- **Deploy**: 2 deployments (dev + prod), separados por `CONVEX_DEPLOY_KEY`.

### Frontend (Next.js en Vercel)

- **App Router**: RSC + streaming, 3 rutas (`/`, `/nodes/[id]`, `/debug`).
- **UI**: Tailwind + shadcn-style + Recharts, modo claro/oscuro sin degradados.
- **Tabs por nodo**: Live, Automatización, Debug, Historial.
- **Deploy**: Vercel con auto-deploy en `git push main`.

### Data Mining (offline)

- **Dataset sintético**: 100k muestras calibradas con FAO-56 + SENAMHI.
- **29 modelos comparados**; ganador: DT depth=12 (99.90% accuracy, 7 KB).
- **Exportación a C** con parity 100% vs sklearn.

---

## Flujo de decisión (loop del ESP32)

```
   ┌────────────────────────────────────┐
   │  Cada 5 s                          │
   │  ┌──────────────────────────────┐  │
   │  │ 1. Leer sensores             │  │
   │  │    real_sensors O sim_sensors │  │
   │  └────────────┬─────────────────┘  │
   │               ▼                    │
   │  ┌──────────────────────────────┐  │
   │  │ 2. ¿Hay override activo?     │  │──── sí ──▶ valve = override
   │  └────────────┬─────────────────┘  │
   │               │ no                 │
   │               ▼                    │
   │  ┌──────────────────────────────┐  │
   │  │ 3. ¿Hay schedule ejecutando?│  │──── sí ──▶ valve = schedule
   │  └────────────┬─────────────────┘  │
   │               │ no                 │
   │               ▼                    │
   │  ┌──────────────────────────────┐  │
   │  │ 4. Edge AI: me_predict()     │  │────▶ valve = 0 o 1
   │  └────────────┬─────────────────┘  │
   │               ▼                    │
   │  ┌──────────────────────────────┐  │
   │  │ 5. ¿Cambio significativo?    │  │
   │  │    (signal, soil > 2%, o 60s)│  │──── sí ──▶ POST /telemetry
   │  └────────────┬─────────────────┘  │
   │               ▼                    │
   │  ┌──────────────────────────────┐  │
   │  │ 6. Activar relé (GPIO 8)     │  │
   │  └──────────────────────────────┘  │
   └────────────────────────────────────┘
```

## Flujo de schedules

```
  UI (Next.js)                Convex                 ESP32
       │                         │                       │
       │── createSchedule ──────▶│                       │
       │                         │── /schedules (30s) ──▶│
       │                         │   (el ESP32 pregunta) │
       │                         │                       │
       │                         │   ESP32:              │
       │                         │   • Guarda en NVS     │
       │                         │   • Dispara cuando    │
       │                         │     hora coincide     │
       │                         │                       │
       │                         │◀── /schedule-event ───│
       │                         │   (cuando se ejecuta) │
       │                         │                       │
       │   ◀── subscription ─────│                       │
       │   (la UI se actualiza)  │                       │
```

## Tablas de Convex

| Tabla | Propósito | Campos clave |
|---|---|---|
| `nodes` | Registro de dispositivos | `node_id`, `firmware`, `last_seen`, `simulation_mode` |
| `telemetry` | Lecturas de sensores | `soil_moisture`, `air_temperature`, `valve_decision`, `source` |
| `events` | Eventos de alto nivel | `type` (schedule_activated, override, error) |
| `commands` | Override manual vigente | `active`, `valve`, `until`, `reason` |
| `schedules` | Reglas de riego | `triggers[]`, `active`, `duration_sec` |
| `device_logs` | Logs HTTP del dispositivo | `type`, `message` |

Detalles completos en [SERVER.md](SERVER.md).

---

## Modos de operación del ESP32

| Modo | `simulation_mode` | Origen de datos | Uso |
|---|---|---|---|
| **Real** (default) | `false` | ADC GPIO 4 + DHT GPIO 5 + rain GPIO 6 | Producción en parque |
| **Simulación** | `true` | `sensors_sim.h` (aleatorio realista) | Demo sin hardware |

El toggle se hace desde la UI → tab **Debug**. El ESP32 sincroniza el flag cada 60 s vía `GET /device-config`.

---

## Decisiones de diseño

| Decisión | Justificación |
|---|---|
| **Edge AI en el ESP32** | Latencia <1 ms, funciona offline, sin dependencia de internet. |
| **Decision Tree (no XGBoost)** | Cabe en 7 KB, accuracy 99.90%, explicable. |
| **Convex (no Postgres propio)** | Realtime out-of-the-box, TypeScript end-to-end, free tier generoso. |
| **HTTP (no MQTT)** | Convex solo soporta HTTP actions. Suficiente para telemetría cada 5–60 s. |
| **Schedules en NVS** | El ESP32 debe regar aunque pierda WiFi. |
| **Logs en buffer circular** | Limita uso de RAM (40 entradas) y ancho de banda (batch cada 15 s). |
| **Sin LCD ni buzzer** | Gestión 100% web; hardware de intemperie propenso a degradarse. |
| **Modo claro/oscuro con variables CSS** | Sin librería extra, transición instantánea, sin FOUC. |

---

## Seguridad

- HTTPS en todas las comunicaciones (Vercel + Convex lo dan por defecto).
- `CONVEX_API_KEY` vacío por ahora (single-tenant, sin auth de usuarios).
- WiFi del parque aislado (red de sensores, sin acceso a internet de usuarios).
- ESP32 detrás de carcasa IP65.
- `.env.local` y `secrets.h` en `.gitignore`.

---

## Costos operativos estimados (1 parque)

| Concepto | Costo mensual |
|---|---|
| Vercel (free tier) | $0 |
| Convex (free tier: 1M funciones/mes) | $0 |
| Energía ESP32 (~0.5W promedio) | ~$0.50 |
| Mantenimiento (limpieza sensores, calibración) | trabajo manual |
| **Total** | **~$0.50/mes** |

Escalando a 10 parques: ~$5/mes + posibles upgrades de plan.
