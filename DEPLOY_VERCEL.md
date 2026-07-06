# Deploy en Vercel — ParqueRiego Cono Sur

Guía paso a paso para desplegar el frontend (Next.js) en **Vercel** y el backend (Convex) en producción.

---

## Arquitectura del deploy

```
┌──────────────────────────┐         ┌──────────────────────┐
│  Vercel (Frontend)       │ ◀─sub───│  Convex Cloud (BaaS) │
│  • Next.js 14 (App R.)   │         │  • queries           │
│  • /                     │         │  • mutations         │
│  • /nodes/[id]           │         │  • http actions      │
│  • /debug                │         │  • DB (6 tablas)     │
│  HTTPS + CDN global      │         │  • prod: parc-riego  │
└──────────────────────────┘         └──────────────────────┘
            ▲                                   ▲
            │                                   │ HTTPS
            │                                   │
            │                          ┌────────┴────────┐
            │                          │   ESP32 físico  │
            └───── navegador ──────────│   (WiFi)        │
                                       └─────────────────┘
```

> **Importante**: Convex y Vercel son servicios independientes. El ESP32 habla con **Convex** (URL `*.convex.site` para HTTP), el navegador habla con **Vercel** (que internamente usa `*.convex.cloud` para datos reactivos).

---

## 1. Pre-requisitos

- Cuenta en [Vercel](https://vercel.com/signup) (gratis)
- Cuenta en [Convex](https://www.convex.dev/) (gratis hasta 1 M funciones/mes)
- `git` instalado
- El proyecto commiteado en GitHub/GitLab/Bitbucket

```bash
# Verificar que el repo está limpio
cd E:\Code\Projects\pp-proyecto-riesgo-final
git status
```

---

## 2. Deploy de Convex (backend) en producción

### 2.1. Crear un deployment "prod"

Convex separa deployments de **dev** (local) y **prod** (nube). Vamos a crear el de prod:

```bash
cd server
npx convex login                    # una sola vez
npx convex deploy --prod            # te pedirá confirmar el nombre del proyecto
```

Salida esperada:

```
✔ Choose project: parque-riego
✔ What name would you like to use for this project? parque-riego
✔ Deploying functions to https://capable-tortoise-595.convex.cloud (team: jose-vergara, project: parque-riego)
✔ Convex functions ready! (3.12s)
```

> La URL del **prod** es del estilo `https://tortuga-1234.convex.cloud`. **Anótala** — la necesitarás para Vercel.

### 2.2. Configurar la URL en el ESP32 físico

Edita `esp32_fisico/src/secrets.h`:

```cpp
#define CONVEX_URL    "https://tu-prod-url.convex.site"
#define FIRMWARE_VERSION  "v1.0.0"
```

Recompila y flashea:

```bash
cd esp32_fisico
.\build.ps1 -Upload
```

### 2.3. (Opcional) Sembrar datos iniciales

El primer deploy tiene las tablas vacías. Puedes insertar un nodo de prueba desde el dashboard una vez tengas la UI levantada, o usar el panel de Convex:

```bash
cd server
npx convex run mutations:createNode --prod -- --node_id="ESP32_FISICO_01" --firmware="v1.0.0"
```

(ajusta el nombre de la mutation si difiere; revisa `server/convex/mutations.ts`)

---

## 3. Deploy de Vercel (frontend)

### 3.1. Conectar el repo

1. Ve a [vercel.com/new](https://vercel.com/new)
2. **Import Git Repository** → busca `pp-proyecto-riesgo-final`
3. Click en **Import**

### 3.2. Configurar el proyecto

| Campo | Valor |
|---|---|
| **Project Name** | `parque-riego` (o el que prefieras, será `https://parque-riego.vercel.app`) |
| **Framework Preset** | Next.js (auto-detectado) |
| **Root Directory** | `server` ⚠️ **muy importante** |
| **Build Command** | `next build` (default) |
| **Output Directory** | `.next` (default) |
| **Install Command** | `npm install` (default) |
| **Node Version** | 20.x (default moderno) |

> ⚠️ **Root Directory = `server`** es crítico. Si lo dejas en la raíz, Vercel intentará instalar las dependencias del repo entero y fallará.

### 3.3. Variables de entorno

En la sección **Environment Variables**, agrega:

| Nombre | Valor | Entornos |
|---|---|---|
| `NEXT_PUBLIC_CONVEX_URL` | `https://tu-prod-url.convex.cloud` | Production, Preview, Development |
| `NEXT_PUBLIC_CONVEX_SITE_URL` | `https://tu-prod-url.convex.site` | Production, Preview, Development |

> ⚠️ **Usa las URL de PROD (las del paso 2.1)**, no las de dev. Las variables `NEXT_PUBLIC_*` se inyectan en el bundle del cliente y deben apuntar al backend público.

### 3.4. Deploy

Click en **Deploy**. Tarda ~1-2 min. Al terminar verás:

```
✔ Build successful
✔ Deployment ready
https://parque-riego.vercel.app
```

---

## 4. Configurar CORS en Convex (si el navegador falla al subscribirse)

Convex permite tráfico desde cualquier origen por defecto, pero si ves errores tipo `CORS policy` en la consola del navegador:

1. Ve al [dashboard de Convex](https://dashboard.convex.dev) → tu proyecto → **Settings**
2. **Authentication** → **Allowed Origins** → agrega:
   - `https://parque-riego.vercel.app`
   - `https://*.vercel.app` (para previews)
   - `http://localhost:3000` (para dev local)

---

## 5. Configurar el ESP32 para producción

### 5.1. Credenciales WiFi estables

Edita `esp32_fisico/src/secrets.h` con la red WiFi final del parque:

```cpp
#define WIFI_SSID     "ParqueRiego_WiFi"
#define WIFI_PASSWORD "una-clave-segura"
#define CONVEX_URL    "https://tu-prod-url.convex.site"
#define NODE_ID       "ESP32_ParqueCentral_01"
```

### 5.2. Compilar y flashear (en sitio)

```bash
cd esp32_fisico
.\build.ps1 -Upload -Monitor
```

### 5.3. Verificar conectividad

Una vez en línea, abre `https://parque-riego.vercel.app` y deberías ver:

- El nodo aparece en el dashboard en ≤ 60 s (primer heartbeat)
- En la tab **Live**: lecturas actualizándose cada 5 s
- En la tab **Debug**: logs HTTP llegando cada 15 s

---

## 6. Dominio personalizado (opcional)

### 6.1. Comprar dominio

Compra un dominio (Namecheap, Cloudflare, Google Domains, etc.) — por ejemplo `parque-riego.com`.

### 6.2. Configurar DNS

En el panel de Vercel:

1. **Settings** → **Domains**
2. Escribe `parque-riego.com` → **Add**
3. Vercel te dará los registros DNS a agregar en tu proveedor:

| Tipo | Nombre | Valor |
|---|---|---|
| `A` | `@` | `76.76.21.21` |
| `CNAME` | `www` | `cname.vercel-dns.com` |

> Los valores exactos los muestra Vercel. Propagación DNS: 5 min – 24 h.

---

## 7. Deploy continuo (CI/CD)

Vercel hace **auto-deploy** en cada `git push`:

- **Push a `main`** → deploy a producción (`https://parque-riego.vercel.app`)
- **Push a otra rama** → deploy a preview (`https://parque-riego-git-mi-rama.vercel.app`)
- **Pull Request** → deploy de preview con URL comentable

No necesitas configurar nada extra.

### Para el backend (Convex)

```bash
# Tras cambios en server/convex/*, redeploy manual:
cd server
npx convex deploy --prod
```

O bien configura un **GitHub Action** que corra `npx convex deploy --prod` en cada push a `main`. Documentación oficial: <https://docs.convex.dev/production/hosting>.

---

## 8. Monitoreo post-deploy

| Qué | Dónde |
|---|---|
| Logs de Vercel | `vercel.com/.../logs` (últimas 24 h gratis, más en planes pagos) |
| Errores de funciones Convex | `dashboard.convex.dev` → tu proyecto → **Logs** |
| Métricas de uso Convex | `dashboard.convex.dev` → **Usage** (funciones, bandwidth, storage) |
| Uptime del ESP32 | Dashboard del frontend, tab **Debug** → "Último seen" |
| Health-check de Vercel | `https://parque-riego.vercel.app/api/health` (si lo creas) |

---

## 9. Rollback

### Frontend (Vercel)

En el dashboard de Vercel → **Deployments** → click en uno anterior → **Promote to Production**. Instantáneo.

### Backend (Convex)

Convex no tiene rollback nativo, pero puedes redeployar un commit anterior:

```bash
cd server
git log --oneline -- convex/    # encontrar el commit bueno
npx convex deploy --prod --code-version <sha-del-commit>
```

---

## 10. Costos estimados (plan gratis)

| Servicio | Límite gratis | Estimado para 1 parque |
|---|---|---|
| Vercel | 100 GB bandwidth, builds ilimitados | ~50 MB/día (10k lecturas) ✓ |
| Convex | 1 M funciones/mes, 0.5 GB storage | ~50k lecturas/mes ✓ |
| ESP32 (energía) | — | ~$0.50/mes en WiFi del parque |
| **Total** | | **$0/mes** (con WiFi del parque) |

Si necesitas >1 M funciones/mes (muchos parques), el plan Convex Pro cuesta ~$25/mes.

---

## Resumen de URLs finales

| Servicio | URL |
|---|---|
| Frontend (Vercel) | `https://parque-riego.vercel.app` |
| Frontend (custom) | `https://parque-riego.com` (si configuraste dominio) |
| Convex cloud (WebSocket) | `https://tu-prod.convex.cloud` |
| Convex site (HTTP) | `https://tu-prod.convex.site` |
| ESP32 → Convex site | `https://tu-prod.convex.site/telemetry` etc. |

---

## Troubleshooting

| Problema | Solución |
|---|---|
| Vercel build falla: "Module not found: convex" | Verifica que **Root Directory = `server`** |
| Frontend no carga datos | Revisa que `NEXT_PUBLIC_CONVEX_URL` apunte a la URL de **prod** |
| ESP32 recibe 401/403 | Verifica que el `NODE_ID` en `secrets.h` esté dado de alta en Convex (crea el nodo desde la UI) |
| CORS error en consola | Agrega el dominio de Vercel a **Allowed Origins** en Convex |
| Build de Vercel muy lento | Vercel hace caché de `node_modules`; el primer build es lento (~2 min), los siguientes ~30 s |
| `npx convex deploy` pide "team" | Si tu cuenta tiene varios teams, selecciona el correcto (en este proyecto: `jose-vergara`) |
