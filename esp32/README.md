# Firmware ESP32 — ParqueRiego Cono Sur

Edge device con IA embebida (Decision Tree depth=12) que decide localmente cuándo regar y reporta a Convex (BaaS).

## Estructura

```
esp32/
├── src/                    # Codigo fuente versionable
│   ├── sketch.ino          # Wrapper Arduino (13 lineas) - NO TOCAR
│   ├── app.h / app.cpp     # Logica principal (setup, loop, estado)
│   ├── sensors.h / .cpp    # DHT22 + soil capacitivo + NTP
│   ├── actuators.h / .cpp  # Rele + LED + buzzer
│   ├── lcd_display.h/.cpp  # LCD 20x4 (solo Wokwi)
│   ├── connectivity.h/.cpp # HTTP client a Convex (NUEVO desde cero)
│   ├── modelo_edge.h       # DT(12) exportado a C (7.0 KB)
│   ├── secrets.h           # Credenciales (gitignored, generado por build.ps1)
│   └── secrets.h.example   # Plantilla de secrets.h
│
├── diagram.json            # Diagrama Wokwi (ESP32 + DHT22 + pot + rele + LED + LCD + buzzer)
├── wokwi.toml              # Config Wokwi (red WiFi, path al ELF)
├── build.ps1               # Compilador PowerShell (inyecta URL de Convex, compila)
├── convex_url.txt          # URL de Convex (1 linea, leida por build.ps1)
│
├── build/                  # Artefactos de compilacion (generados)
└── staging/                # Sketch temporal para arduino-cli (generado)
```

## Uso rapido

### 1. Instalar la extension de Wokwi para VSCode (una sola vez)

1. Abrir VSCode
2. Extensions (Ctrl+Shift+X) → buscar "Wokwi"
3. Instalar "Wokwi for VSCode" por Wokwi
4. F1 → "Wokwi: Request a new License" → seguir el wizard (licencia gratuita)

### 2. Abrir el proyecto

```powershell
cd E:\Code\Projects\pp-proyecto-riesgo-final\esp32
code esp32.code-workspace
```

O desde VSCode: File → Open Workspace → seleccionar `esp32.code-workspace`.

### 3. Configurar la URL de Convex

Editar `convex_url.txt` con la URL de tu deployment:

```
https://your-deployment.convex.site
```

### 4. Compilar

Apretar **F1** → "Tasks: Run Task" → **build-esp32**.

O desde terminal:

```powershell
.\build.ps1
```

El script:
1. Lee `convex_url.txt`
2. Inyecta la URL en `src/secrets.h`
3. Compila con `arduino-cli` (board: esp32:esp32:esp32doit-devkit-v1)
4. Genera `build/staging.ino.elf` y `build/staging.ino.bin`

### 5. Simular en Wokwi (sin abrir el navegador)

**F1** → **"Wokwi: Start Simulator"**

Wokwi abre una pestaña dentro de VSCode y arranca la simulación con el ELF compilado.

### Atajos utiles

- `Ctrl+Shift+P` → "Wokwi: Start Simulator"
- `Ctrl+Shift+P` → "Wokwi: Stop Simulator"
- `Ctrl+Shift+P` → "Wokwi: Restart Simulator"

## Comportamiento en runtime

### Offline-first

El edge decide localmente con el DT(12) sin esperar al backend. Si no hay WiFi o Convex no responde, el riego sigue funcionando (modo degradado).

### Telemetría inteligente (no spam)

Solo se envian POSTs cuando:
- El estado de la válvula cambió (ON↔OFF)
- La humedad del suelo cambió > 2%
- Pasaron 30 s desde el último POST

Esto reduce tráfico a ~720 POSTs/día en el peor caso (cada 30s) y ~5-50 POSTs/día en operación normal.

### Latencia de comandos (override)

El ESP32 hace polling de `/commands` cada **10 segundos** → latencia máxima de 10s para que un override del usuario se aplique.

### Heartbeat

Cada 60 s, el ESP32 envía un POST mínimo a `/heartbeat` para mantener la sesión y reportar uptime.

## Mapeo de pines

| Pin | Función | Tipo | Notas |
|---|---|---|---|
| GPIO 4 | DHT22 data | OneWire | Pull-up 10 kΩ a 3.3V |
| GPIO 34 | Soil sensor | ADC | Solo lectura (pin input-only) |
| GPIO 26 | Relé IN | Digital | Active-low |
| GPIO 25 | Buzzer | PWM | Alertas |
| GPIO 2 | LED onboard | Digital | Status (built-in) |
| GPIO 16-22 | LCD 20x4 | Digital | RS, E, D4-D7 |

## Modelo IA

- **Algoritmo**: Decision Tree (depth=12)
- **Tamaño en flash**: 7.0 KB (4.1 KB de modelo + 2.9 KB de headers)
- **Parity test sklearn ↔ C**: 100% (2000 muestras)
- **Features (5)**: `soil_moisture`, `air_temperature`, `air_humidity`, `hour_of_day`, `month`
- **Salida**: 0 (no regar) o 1 (regar)

Para reentrenar:
```powershell
.venv\Scripts\python.exe data_mining\scripts\entrenar_modelos.py
.venv\Scripts\python.exe data_mining\scripts\exportar_a_c.py
Copy-Item data_mining\models\modelo_edge.h esp32\src\modelo_edge.h -Force
.\build.ps1
```

## API esperada del backend (Convex)

| Endpoint | Método | Body | Respuesta |
|---|---|---|---|
| `/telemetry` | POST | `{node_id, soil_moisture, air_temperature, air_humidity, hour_of_day, month, valve_decision, source, timestamp, firmware}` | `{ok: true, id: "..."}` |
| `/heartbeat` | POST | `{node_id, source: "heartbeat", firmware, valve_state, uptime_s}` | `{ok: true}` |
| `/commands` | GET | — | `{active: bool, command: 0\|1, source: "manual"\|"schedule", until: "ISO"}` |
| `/schedules` | GET | — | `[{cron, duration_min, days}]` |

## Diferencias con reference/pre-rework

| Aspecto | Reference (viejo) | Rework (nuevo) |
|---|---|---|
| Backend | Flask + Firebase | **Convex** (NUEVO) |
| Modelo | DT depth=8 (4.1 KB) | **DT depth=12 (7.0 KB)** |
| Features | 3 (moi, temp, time) | **5** (+ hum, month) |
| Hora/mes | Calculada desde boot | **NTP via WiFi** |
| LCD | 4 filas con cache | 4 filas con cache (igual) |
| Pantalla | Incluida en BOM | **Solo simulación** (fuera de BOM real) |
| HTTP client | Lógica acoplada al sketch | **Módulo `connectivity.cpp` separado** |
| Modulos | Todo en 1 archivo (507 líneas) | **6 archivos modulares** (~1900 líneas total, pero organizado) |
| Telemetría | Cada 5s sin filtrar | **Inteligente** (cambios significativos o 30s) |
| Latencia comandos | 3s | **10s** (más eficiente) |
| BaaS | Firebase RTDB (jerárquica) | **Convex** (reactivo) |

## Compilación

**Resultado actual**:
- Flash: 1 074 194 bytes (81% de 1 310 720 disponibles)
- RAM: 49 096 bytes (14% de 327 680)
- Warnings: 0
- Errors: 0
