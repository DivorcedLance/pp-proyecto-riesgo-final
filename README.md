# ParqueRiego Cono Sur

Sistema de **riego inteligente para parques urbanos** del Cono Sur de Lima, Perú, basado en **Edge AI** (Decision Tree entrenado offline + inferencia en el ESP32) con **backend reactivo** (Convex) y **frontend web moderno** (Next.js 14 desplegado en Vercel).

**Métricas del modelo:** 99.90% accuracy · 99.77% F1 · 7 KB en flash.

---

## Tabla de contenidos

| Documento | Contenido |
|---|---|
| **[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)** | Diagrama global, componentes, flujo de datos, decisiones de diseño |
| **[docs/SERVER.md](docs/SERVER.md)** | Next.js 14, Convex (schema, queries, mutations, HTTP), deploy en Vercel |
| **[docs/ESP32.md](docs/ESP32.md)** | Firmware del ESP32, BOM, conexiones, implementación en parque real, simulación Wokwi |
| **[docs/COMPRA.md](docs/COMPRA.md)** | 🛒 Guía de compra e instalación paso a paso (lista de componentes en S/. PEN con links peruanos) |
| **[DEPLOY_VERCEL.md](DEPLOY_VERCEL.md)** | Paso a paso para deploy a Vercel + Convex prod |
| **[data_mining/README.md](data_mining/README.md)** | Pipeline de ML: dataset, entrenamiento, exportación a C |

---

## Quick start

### 1. Levantar el dashboard (Next.js + Convex)

```powershell
cd server
npm install
npx convex dev               # primera vez: login + crear proyecto
npm run dev                  # http://localhost:3000
```

### 2. Simular el ESP32 en Wokwi (sin hardware)

```powershell
cd esp32
.\build.ps1
# Luego abre https://wokwi.com y carga esp32/diagram.json
```

### 3. Compilar y flashear el ESP32 físico

```powershell
cd esp32_fisico
.\build.ps1 -Upload          # detecta COM automáticamente
.\build.ps1 -Monitor         # + abre Serial Monitor @ 115200
```

### 4. Deploy a producción

Ver [DEPLOY_VERCEL.md](DEPLOY_VERCEL.md).

---

## Estructura del repositorio

```
.
├── server/                      # Next.js 14 + Convex
│   ├── app/                     # Rutas (App Router)
│   ├── components/              # UI (ThemeProvider, Tabs, etc.)
│   └── convex/                  # Schema, queries, mutations, HTTP
│
├── data_mining/                 # Pipeline de ML (offline)
│   ├── scripts/                 # generar, validar, EDA, entrenar, exportar
│   ├── datasets/                # Dataset sintético (100k muestras)
│   ├── models/                  # DT depth=12 → modelo_edge.h
│   └── reports/                 # 8 gráficos comparativos
│
├── esp32/                       # Simulación Wokwi (sin LCD, sin buzzer)
│   ├── src/                     # Mismo código que el real
│   ├── diagram.json             # Wokwi
│   └── build.ps1                # Compilador
│
├── esp32_fisico/                # Firmware del ESP32-S3 físico (dev)
│   ├── src/                     # sketch.ino + módulos
│   ├── build.ps1                # Compilar / Flashear / Monitor
│   └── secrets.h.example        # Plantilla de credenciales
│
├── esp32_fisico_prod/           # Build de producción (compile-only)
│   ├── src/                     # Apunta a Convex prod
│   ├── build/                   # staging.ino.bin listo para flashear
│   └── README.md
│
├── docs/                        # Documentación
│   ├── ARCHITECTURE.md          # Arquitectura global
│   ├── SERVER.md                # Next + Convex
│   ├── ESP32.md                 # ESP32 + componentes + Wokwi
│   ├── COMPRA.md                # Guía de compra e instalación (S/. PEN)
│   └── esp32/                   # Imágenes / diagramas adjuntos
│       └── wiring-diagram.svg   # Diagrama de conexión del ESP32
│
├── DEPLOY_VERCEL.md             # Guía de deploy
└── README.md                    # Este archivo
```

---

## URLs de la app en producción

| Servicio | URL | Notas |
|---|---|---|
| UI (Vercel) | `https://parque-riego.vercel.app` | Dashboard para el navegador |
| Convex (WebSocket) | `https://industrious-clownfish-507.convex.cloud` | Datos reactivos al frontend |
| Convex (HTTP) | `https://industrious-clownfish-507.convex.site` | **El ESP32 habla aquí** |
| Convex dev | `https://capable-tortoise-595.convex.site` | Para Wokwi y desarrollo local |

> El ESP32 habla con `*.convex.site`. El navegador habla con `vercel.app`. Vercel internamente usa `*.convex.cloud` para los datos reactivos.

---

## Stack

| Capa | Tecnología |
|---|---|
| **Frontend** | Next.js 14 (App Router, RSC) + Tailwind + Recharts |
| **BaaS** | Convex (reactive, type-safe, HTTP actions) |
| **Deploy frontend** | Vercel (auto-deploy en `git push`) |
| **Edge AI** | ESP32-S3 + Arduino + Decision Tree en C (7 KB) |
| **Simulación ESP32** | Wokwi (mismo firmware que el real) |
| **Data Mining** | Python 3.10 + scikit-learn + Jupyter |

---

## Características clave

- **Edge AI**: las decisiones de riego se toman en el ESP32 sin esperar al backend.
- **Offline-first**: el ESP32 funciona sin internet, sincroniza cuando puede.
- **Modo dual**: REAL (sensores) ↔ SIMULACIÓN (datos aleatorios), toggleable desde la UI.
- **Telemetría reactiva**: el frontend se actualiza en tiempo real vía Convex.
- **Control manual**: el operador puede forzar ON/OFF de la válvula.
- **Schedules**: reglas de riego recurrentes (cron-like, múltiples triggers).
- **Logs en vivo**: la tab Debug muestra los requests HTTP del ESP32 con auto-refresh.
- **Modo claro/oscuro**: toggle en la nav, persistido en localStorage.

---

## Licencia

MIT
