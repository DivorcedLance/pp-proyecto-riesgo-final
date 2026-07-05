# backend/  --  Lo que va al deploy

Servidor Flask + dashboard HTML + modelo Edge AI pre-compilado.
Esta carpeta es autocontenida: con `app.py` + `templates/` + `static/` +
`modelo_edge.h` + `requirements.txt` ya podes hacer deploy.

## Contenido

| Archivo | Que hace |
|---|---|
| `app.py`            | Flask + endpoints REST + sirve el dashboard HTML |
| `modelo_edge.h`     | Decision Tree exportado a C puro (15.6 KB, 147 nodos) |
| `requirements.txt`  | Dependencias de Python |
| `pytest.ini`        | Configuracion de pytest |
| `.env.example`      | Plantilla de variables de entorno |
| `telegram_setup.txt`| Guia paso a paso para configurar el bot de Telegram |
| `templates/`        | Dashboard HTML (Jinja2) |
| `static/`           | CSS + JS del dashboard |
| `tests/`            | 30 tests pytest (no se deployan, solo dev) |

## Arranque (sin la raiz)

```powershell
# Activar el venv del proyecto (en la raiz)
& "..\..venv\Scripts\Activate.ps1"

# O ejecutar directo con el python del venv
& "..\.venv\Scripts\python.exe" app.py
```

## Endpoints REST

| Metodo | Path                       | Descripcion |
|--------|----------------------------|-------------|
| GET    | `/`                        | Dashboard HTML |
| GET    | `/health`                  | Estado del servidor |
| POST   | `/api/iot/telemetry`       | ESP32 reporta lectura + decision |
| POST   | `/api/iot/override`        | Override manual desde dashboard/bot |
| GET    | `/api/iot/status`          | Ultima telemetria + override activo |
| POST   | `/api/telegram/webhook`    | Mensajes del bot de Telegram |

## Tests

```powershell
# Desde esta carpeta o desde la raiz
..\.venv\Scripts\python.exe -m pytest tests\ -v
```

Espera 30 tests, ~2 segundos.

## Variables de entorno

Ver `.env.example`. Requeridas:
- `FIREBASE_URL` -- URL de Firebase RTDB (o dejar vacia para modo degradado)

Opcionales:
- `TELEGRAM_BOT_TOKEN`, `TELEGRAM_CHAT_ID` -- para alertas por Telegram
- `PORT` -- default 5000
- `FLASK_DEBUG` -- default false
