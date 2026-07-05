# Sistema Inteligente de Riego -- Edge AI (TinyML)

**Universidad Nacional Mayor de San Marcos -- FISI**
Practicas Pre-Profesionales · Lima, Peru · 2026-1 · Grupo 2

**Clasificacion binaria Edge AI** sobre ESP32 con supervision cloud opcional
(Flask + Firebase + Telegram) para parques urbanos del Cono Sur de Lima.

---

## Estructura del repositorio

```
pp-proyecto-riesgo-final/
├── .venv/                    # Python virtualenv con todas las dependencias
├── README.md                 # Este archivo
├── start.ps1                 # Script unico para arrancar todo
├── stop.ps1                  # Script para detener el server
├── .gitignore
│
├── backend/                  # Lo que va al deploy
│   ├── app.py                # Flask + dashboard HTML
│   ├── modelo_edge.h         # DT(8) exportado a C puro (15.6 KB)
│   ├── requirements.txt
│   ├── pytest.ini
│   ├── .env.example
│   ├── telegram_setup.txt
│   ├── templates/            # Dashboard HTML
│   ├── static/               # CSS + JS
│   └── tests/                # 30 tests pytest
│
├── esp32/                    # Firmware del nodo IoT
│   ├── sketch.ino            # Edge AI firmware
│   ├── diagram.json          # Diagrama Wokwi
│   ├── wokwi.toml
│   ├── build.ps1             # Compilador + inyeccion de URL
│   ├── tunnel.txt            # URL del tunnel (backend)
│   └── README.md
│
└── data_mining/              # Pipeline de entrenamiento
    ├── proyecto_ml_completo.py    # Reentrena el DT(8) y regenera modelo_edge.h
    ├── modelo_edge.h              # copia del modelo entrenado
    ├── dataset/
    │   └── generar_tarp_sintetico.py   # Genera TARP sintetico (100k filas)
    ├── modelos/                    # Comparativa DT/RF/GB
    │   └── comparativa_modelos.py     # Script de la Tabla 2 del MD
    └── README.md
```

---

## Arranque rapido (1 comando)

```powershell
# Desde la raiz del proyecto, abre PowerShell y corre:
.\start.ps1
```

El script:
1. Verifica que `.venv` exista (lo crea si no)
2. Instala las dependencias de `backend/requirements.txt`
3. Crea `backend/.env` desde `.env.example` si no existe
4. Genera `data_mining/dataset/TARP.csv` si no existe (dataset sintetico)
5. Arranca el Flask en `http://localhost:5000/`

Para detener todo: **Ctrl+C** en la terminal, o `.\stop.ps1`.

---

## Arranque manual (paso a paso)

### 1) Preparar el entorno

```powershell
# 1.1 Crear el venv (si no existe)
& "C:\Users\divor\AppData\Local\Programs\Python\Python313\python.exe" -m venv .venv

# 1.2 Instalar dependencias
.\.venv\Scripts\python.exe -m pip install -r backend/requirements.txt
```

### 2) Configurar variables de entorno

```powershell
# 2.1 Copiar la plantilla
Copy-Item backend\.env.example backend\.env

# 2.2 Editar backend\.env con tu FIREBASE_URL y (opcional) tokens de Telegram
notepad backend\.env
```

### 3) Generar el dataset (solo la primera vez)

```powershell
# Genera data_mining/dataset/TARP.csv (100,000 muestras sinteticas)
.\.venv\Scripts\python.exe data_mining\dataset\generar_tarp_sintetico.py
```

### 4) Entrenar el modelo (opcional, ya hay un modelo entrenado)

```powershell
# Reentrena el DT(8) y regenera backend/modelo_edge.h + data_mining/modelo_edge.h
.\.venv\Scripts\python.exe data_mining\proyecto_ml_completo.py
```

### 5) Correr los tests (validacion)

```powershell
# 30 tests, ~2 s
.\.venv\Scripts\python.exe -m pytest backend\tests\ -v
```

### 6) Arrancar el backend

```powershell
.\.venv\Scripts\python.exe backend\app.py
```

Abrir `http://localhost:5000/` en el browser.

### 7) Simular el ESP32 (opcional)

```powershell
# 7.1 Crear un tunnel publico (ngrok o localtunnel)
npx localtunnel --port 5000
#   -> devuelve una URL https://xxxx.loca.lt

# 7.2 Pegar esa URL en esp32/tunnel.txt (1 sola linea)
# 7.3 Compilar el firmware
powershell -ExecutionPolicy Bypass -File esp32\build.ps1

# 7.4 Abrir esp32/ en VSCode con la extension Wokwi instalada
#     F1 -> Wokwi: Start Simulator
```

---

## Variables de entorno

| Variable | Descripcion | Ejemplo |
|----------|-------------|---------|
| `FIREBASE_URL` | URL base de Firebase RTDB | `https://xxx-rtdb.firebaseio.com` |
| `TELEGRAM_BOT_TOKEN` | Token del bot de Telegram (opcional) | `1234567890:AAFxxx...` |
| `TELEGRAM_CHAT_ID` | ID del chat destino (opcional) | `123456789` |
| `API_BASE_URL` | URL del backend (para el dashboard) | `http://localhost:5000` |
| `PORT` | Puerto del Flask | `5000` |
| `FLASK_DEBUG` | Modo debug | `false` |
| `TARP_CSV` | Ruta al dataset TARP real (opcional) | `C:\datos\TARP.csv` |

---

## Endpoints de la API

| Metodo | Path                       | Descripcion |
|--------|----------------------------|-------------|
| GET    | `/`                        | Dashboard HTML |
| GET    | `/health`                  | Estado del servidor |
| POST   | `/api/iot/telemetry`       | ESP32 reporta lectura + decision |
| POST   | `/api/iot/override`        | Override manual desde dashboard/bot |
| GET    | `/api/iot/status`          | Ultima telemetria + override activo |
| POST   | `/api/telegram/webhook`    | Mensajes del bot de Telegram |

---

## Stack tecnologico

- **Edge AI (ESP32)**: Decision Tree Classifier (max_depth=8) en C puro
- **Sensores**: SEN0193 (humedad de suelo) + DHT22 (temperatura/aire)
- **Actuador**: Rele 5V -> electrovalvula solenoide
- **Cloud**: Flask 3 + Firebase RTDB + Telegram Bot
- **Dashboard**: HTML/CSS/JS nativo (sin frameworks)
- **ML**: scikit-learn (entrenamiento offline, no en produccion)
