# Server — Next.js 14 + Convex

El backend completo del sistema vive en `server/`:

- **Next.js 14** (App Router, RSC) → frontend, deployado en Vercel.
- **Convex** → BaaS reactivo (DB + queries + mutations + HTTP actions).

## Estructura

```
server/
├── app/                          # Next.js App Router
│   ├── layout.tsx                # ThemeProvider + ThemeToggle
│   ├── page.tsx                  # Dashboard de nodos
│   ├── globals.css               # Variables CSS (light/dark, sin degradados)
│   ├── debug/page.tsx            # Vista global de logs
│   └── nodes/[id]/page.tsx       # Detalle de nodo (4 tabs)
│
├── components/
│   ├── ThemeProvider.tsx         # Contexto de tema (localStorage)
│   ├── ThemeToggle.tsx           # Botón sol/luna
│   └── ui/                       # Card, Button, Tabs, etc.
│
├── convex/
│   ├── schema.ts                 # 6 tablas
│   ├── queries.ts                # 12 queries
│   ├── mutations.ts              # 16 mutations
│   ├── http.ts                   # 9 HTTP actions
│   └── _generated/               # Auto-generado por Convex CLI
│
├── lib/                          # Hooks, utils
├── styles/                       # Tailwind globals
├── public/                       # Assets
├── next.config.js
├── tailwind.config.js
└── package.json
```

## Convex — Schema (`server/convex/schema.ts`)

### Tablas

| Tabla | Campos |
|---|---|
| `nodes` | `node_id`, `name?`, `location?`, `firmware?`, `first_seen`, `last_seen`, `last_heartbeat?`, `status`, `simulation_mode?` |
| `telemetry` | `node_id`, `timestamp`, `soil_moisture`, `air_temperature`, `air_humidity`, `hour_of_day`, `month`, `valve_decision`, `source`, `firmware?`, `received_at` |
| `events` | `node_id`, `type`, `message`, `data?`, `timestamp` |
| `commands` | `node_id`, `active`, `command`, `source`, `reason?`, `until?`, `created_at` |
| `schedules` | `node_id`, `name`, `triggers[]`, `active`, `duration_sec`, `created_at`, `updated_at` |
| `device_logs` | `node_id`, `type`, `message`, `data?`, `timestamp` |

### Índices (para queries rápidas)

- `nodes.by_node_id`
- `telemetry.by_node_id_timestamp`
- `telemetry.by_node_id`
- `events.by_node_id_timestamp`
- `commands.by_node_id`
- `schedules.by_node_id`
- `device_logs.by_node_id_timestamp`

## Convex — Queries (`convex/queries.ts`)

| Función | Args | Devuelve |
|---|---|---|
| `listNodes` | — | Todos los nodos |
| `getNode` | `node_id` | Un nodo |
| `getState` | `node_id` | Estado (cache) del nodo |
| `listStates` | — | Todos los estados |
| `getRecentTelemetry` | `node_id, limit` | Últimas N lecturas |
| `getActiveCommand` | `node_id` | Override vigente (o null) |
| `listSchedules` | `node_id` | Schedules del nodo |
| `listEvents` | `limit?` | Eventos globales |
| `listEventsByNode` | `node_id, limit` | Últimos N eventos de un nodo |
| `getStats` | `node_id` | Estadísticas agregadas |
| `getDeviceConfig` | `node_id` | Config leída por el ESP32 |
| `getDeviceLogs` | `node_id, limit` | Logs recientes del dispositivo |

## Convex — Mutations (`convex/mutations.ts`)

| Función | Efecto |
|---|---|
| `upsertNode` | Crea o actualiza un nodo (auto-registro desde ESP32) |
| `upsertState` | Cache del último valor (espejo de telemetry) |
| `updateValveState` | Actualiza estado de válvula |
| `insertTelemetry` | Recibe una lectura |
| `setCommand` | Activa override |
| `clearCommand` | Cancela override |
| `createSchedule` | Crea schedule |
| `updateSchedule` | Modifica schedule |
| `setActiveSchedule` | Marca schedule activo (inserta evento) |
| `deleteSchedule` | Elimina schedule |
| `logEvent` | Inserta evento de alto nivel |
| `setSimulationMode` | Activa/desactiva simulación en un nodo |
| `insertDeviceLog` | Recibe un log |
| `insertDeviceLogs` | Recibe batch de logs |
| `truncateAll` | Limpia todas las tablas (solo dev) |
| `truncateTableM` | Limpia una tabla específica (solo dev) |

## Convex — HTTP actions (`convex/http.ts`)

Las URL que el ESP32 consume:

| Método | Path | Body / Query | Respuesta |
|---|---|---|---|
| `GET` | `/` | — | `{status, service, timestamp}` (health check) |
| `POST` | `/telemetry` | `{node_id, soil_moisture, ..., valve_decision, source, hour, month, firmware}` | `{ok, received_at}` |
| `POST` | `/heartbeat` | `{node_id, firmware, valve_state?, uptime_s}` | `{ok}` |
| `GET` | `/commands?node_id=X` | — | `{active, command, source, until}` o `{active:false}` |
| `GET` | `/schedules?node_id=X` | — | `{schedules[]}` |
| `POST` | `/schedules-sync` | `{node_id}` | `{schedules[]}` (canonical desde Convex) |
| `POST` | `/schedule-event` | `{node_id, schedule_id, schedule_name, duration_sec}` | `{ok}` |
| `GET` | `/device-config?node_id=X` | — | `{simulation_mode, firmware, last_seen, last_heartbeat}` |
| `POST` | `/logs` | `{logs: [{node_id, type, message, data, timestamp}]}` | `{ok, count}` |

### Verificación rápida

```powershell
# Health check
curl "https://industrious-clownfish-507.convex.site/"

# Comando activo
curl "https://industrious-clownfish-507.convex.site/commands?node_id=ESP32_FISICO_01"

# Schedules
curl "https://industrious-clownfish-507.convex.site/schedules?node_id=ESP32_FISICO_01"

# Device config
curl "https://industrious-clownfish-507.convex.site/device-config?node_id=ESP32_FISICO_01"
```

---

## Frontend — Next.js

### Rutas

| Ruta | Descripción |
|---|---|
| `/` | Dashboard de nodos (cards con estado, último evento) |
| `/nodes/[id]` | Detalle del nodo (4 tabs) |
| `/debug` | Vista global de logs y eventos |

### Tabs del detalle de nodo (`/nodes/[id]`)

| Tab | Contenido |
|---|---|
| **Live** | Lecturas en tiempo real, decisión actual, métricas (MOI, T, H) |
| **Automatización** | Control manual (ON/OFF 1h/24h) + CRUD de schedules con triggers |
| **Debug** | Info del dispositivo, toggle **REAL ↔ SIMULACIÓN**, logs en vivo, control manual |
| **Historial** | Tabla de últimas 20 lecturas + listado completo de eventos |

### Componentes clave

- `ThemeProvider.tsx` — Contexto React con persistencia en `localStorage` (`parque-riego-theme`).
- `ThemeToggle.tsx` — Botón sol/luna en la nav.
- `app/globals.css` — Variables CSS para `.dark` y `.light`. **Sin degradados** (`bg-gradient-*`, `backdrop-blur`, `glow`).
- Tabs sin librería externa (implementación propia basada en `useState`).

### Modo claro/oscuro

- Implementado con **CSS variables**, no con `dark:` prefix de Tailwind en cada componente.
- Toggle persiste en `localStorage`.
- `suppressHydrationWarning` en `<html>` para evitar mismatch con SSR.

### Stack UI

- **Tailwind CSS** (utility-first, sin `bg-gradient-*`).
- **shadcn-style** (Card, Button, Input, Tabs, Switch — implementación propia).
- **Recharts** para gráficos de telemetría.
- **Convex React client** (`useQuery`, `useMutation`).

---

## Variables de entorno

### Vercel (producción)

| Variable | Valor |
|---|---|
| `NEXT_PUBLIC_CONVEX_URL` | `https://industrious-clownfish-507.convex.cloud` |
| `NEXT_PUBLIC_CONVEX_SITE_URL` | `https://industrious-clownfish-507.convex.site` |

### Local (`.env.local` — gitignored)

```
CONVEX_DEPLOYMENT=dev:capable-tortoise-595
NEXT_PUBLIC_CONVEX_URL=https://capable-tortoise-595.convex.cloud
NEXT_PUBLIC_CONVEX_SITE_URL=https://capable-tortoise-595.convex.site
```

---

## Deploy

Ver [DEPLOY_VERCEL.md](../DEPLOY_VERCEL.md) para el paso a paso completo.

**TL;DR**:

1. `npx convex deploy` con `CONVEX_DEPLOY_KEY=prod:...` (obtenido del dashboard).
2. Importar repo en Vercel → **Root Directory = `server`** → agregar env vars → Deploy.

---

## Comandos útiles

```powershell
# Desarrollo local
cd server
npx convex dev               # sincroniza funciones + genera _generated/
npm run dev                  # http://localhost:3000

# Deploy a prod
$env:CONVEX_DEPLOY_KEY = "prod:tu-key:xxxxx"
npx convex deploy

# Truncar tablas (solo dev)
npx convex run mutations:truncateAll
```

---

## Troubleshooting

| Problema | Solución |
|---|---|
| `useQuery` devuelve `undefined` | La suscripción no se ha inicializado; verificar `node_id` correcto. |
| Frontend no muestra datos | Verificar que `NEXT_PUBLIC_CONVEX_URL` apunte a prod, no dev. |
| CORS error | En `dashboard.convex.dev` → Settings → Allowed Origins → agregar dominio de Vercel. |
| `npx convex dev` pide "team" | Si tienes varios teams, seleccionar el correcto. |
| Build de Vercel falla | Verificar **Root Directory = `server`** en la config del proyecto. |
