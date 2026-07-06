# Backend — ParqueRiego Cono Sur (Next.js + Convex)

## Stack
- **Next.js 14** (App Router) — frontend + páginas de debug
- **Convex** — BaaS reactivo (DB + HTTP actions + queries reactivas)
- **Tailwind CSS** — estilos
- **Recharts** — gráficos
- **shadcn/ui-style** — componentes UI

## Estructura
```
server/
├── app/                    # Paginas Next.js
│   ├── page.tsx            # Dashboard principal
│   ├── nodes/              # Lista de nodos
│   ├── control/            # Override manual (forzar ON/OFF)
│   ├── schedules/          # Reglas recurrentes
│   ├── debug/              # Inspeccion de bajo nivel + tests HTTP
│   ├── layout.tsx          # Layout + nav
│   └── globals.css         # Tema dark con acentos verdes
├── convex/                 # Backend BaaS
│   ├── schema.ts           # Tablas: nodes, telemetry, state, commands, schedules, events
│   ├── http.ts             # HTTP actions: /telemetry, /heartbeat, /commands, /schedules, /
│   ├── queries.ts          # Queries: listNodes, getRecentTelemetry, getStats, ...
│   ├── mutations.ts        # Mutations: setCommand, clearCommand, createSchedule, ...
│   └── convex.config.ts    # Config del deployment
├── components/             # Componentes UI
│   ├── ui/card.tsx         # Card, Button, Input
│   └── ConvexClientProvider.tsx
├── lib/utils.ts            # cn() helper
└── .env.example
```

## Endpoints HTTP (Convex)

| Método | Path | Body | Uso |
|---|---|---|---|
| `POST` | `/telemetry` | `{node_id, soil_moisture, air_temperature, air_humidity, hour_of_day, month, valve_decision, source, timestamp, firmware}` | ESP32 → Convex |
| `POST` | `/heartbeat` | `{node_id, source, firmware, valve_state, uptime_s}` | Keep-alive |
| `GET`  | `/commands?node_id=X` | — | ESP32 polling override |
| `GET`  | `/schedules?node_id=X` | — | Debug |
| `GET`  | `/` | — | Health check |

## Setup (una sola vez)

### 1. Crear cuenta en Convex (gratis)

1. Ir a https://convex.dev
2. Sign in (GitHub o email)
3. Crear un proyecto nuevo (nombre: `parque-riego-cono-sur`)

### 2. Inicializar Convex

```powershell
cd E:\Code\Projects\pp-proyecto-riesgo-final\server
npx convex dev
```

La primera vez pregunta:
- `Project name:` → escribir el nombre del proyecto
- Abre el navegador para autenticar
- Elige el team (o crea uno)
- Te da una URL: `https://xxx.convex.cloud`

**Importante**: copia esa URL. La vas a necesitar.

### 3. Configurar el .env

```powershell
# Crear .env con la URL de Convex
Copy-Item .env.example .env
# Editar .env y pegar la URL
notepad .env
```

Quedaría así:
```
NEXT_PUBLIC_CONVEX_URL=https://tu-deployment.convex.site
```

### 4. Arrancar el backend (dos terminales)

**Terminal 1 — Convex dev (escucha cambios en `convex/`):**
```powershell
cd E:\Code\Projects\pp-proyecto-riesgo-final\server
npx convex dev
```

**Terminal 2 — Next.js (frontend en http://localhost:3000):**
```powershell
cd E:\Code\Projects\pp-proyecto-riesgo-final\server
npm run dev
```

Abre http://localhost:3000

## 5. Apuntar el ESP32 al backend

Una vez que Convex te da la URL (`https://xxx.convex.site`), actualiza el ESP32:

```powershell
# Editar
notepad E:\Code\Projects\pp-proyecto-riesgo-final\esp32\convex_url.txt

# Poner la URL exacta (sin slash final)
# https://xxx.convex.site

# Recompilar
cd E:\Code\Projects\pp-proyecto-riesgo-final\esp32
.\build.ps1
```

Recarga el simulador de Wokwi. Verás en el LCD:
- `*` en la esquina (WiFi OK + backend OK)

## Páginas

| Ruta | Para qué sirve |
|---|---|
| `/` | Dashboard: KPIs + gráficos en tiempo real |
| `/nodes` | Estado de cada ESP32 (MOI, temp, humedad, válvula) |
| `/control` | Forzar ON/OFF del relé desde la UI |
| `/schedules` | Crear reglas recurrentes (cron-like) |
| `/debug` | Probar endpoints HTTP, ver DB raw, log de eventos |

## Comandos útiles

```powershell
# Levantar Convex + Next.js
npx convex dev          # terminal 1
npm run dev             # terminal 2

# Deployar a produccion (opcional)
npx convex deploy       # crea deployment prod
vercel deploy           # o cualquier host para Next.js

# Reentrenar el modelo y reexportar (no requiere reiniciar Convex)
cd ..\data_mining
.venv\Scripts\python.exe scripts\entrenar_modelos.py
.venv\Scripts\python.exe scripts\exportar_a_c.py
Copy-Item -Force models\modelo_edge.h ..\esp32\src\modelo_edge.h
```

## Troubleshooting

| Problema | Solución |
|---|---|
| `Cannot find module '@/convex/_generated/api'` | Correr `npx convex dev` la primera vez genera la carpeta |
| Dashboard no muestra datos | Verificar que el ESP32 está posteando (ver `/debug`) |
| HTTP 404 al ESP32 | Revisar `convex_url.txt` + recompilar firmware |
| NTP no sincroniza en Wokwi | El simulador de Wokwi a veces no tiene internet; normal en sandbox |
