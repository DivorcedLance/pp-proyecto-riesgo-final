# ESP32 Físico — ParqueRiego (Demo)

Sketch para el **ESP32 físico** conectado por USB a tu PC. NO toca la simulación de Wokwi (`/esp32`).

## ¿Qué hace?

- Se conecta a WiFi `Note 14` con password `idiomas123`
- Sincroniza hora via NTP
- Genera **lecturas de sensores aleatorias pero realistas** (la humedad del suelo decrece con el tiempo, sube al "regar", temperatura con patrón sinusoidal)
- Cada 5 segundos decide si regar (lógica heurística simple)
- **Imprime una tabla en el Serial Monitor** con todos los valores
- **POST a Convex** (mismo backend que la simulación) para ver los datos en el dashboard

## Estructura

```
esp32_fisico/
├── src/
│   ├── sketch.ino          (loop principal)
│   ├── sensors_sim.h/.cpp  (generador de datos aleatorios realistas)
│   ├── connectivity.h/.cpp (HTTP client a Convex, simple)
│   ├── secrets.h           (WiFi "Note 14" / "idiomas123" + Convex URL)
├── build.ps1               (compila, detecta USB, flashea)
├── esp32_fisico.code-workspace
└── README.md
```

## Comandos

### 1. Conectar el ESP32 por USB

1. Conecta el ESP32 con cable USB a tu PC
2. Instala drivers si es necesario:
   - **CH340** (clones baratos): https://www.wch-ic.com/downloads/CH341SER_EXE.html
   - **CP2102** (oficiales): https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers

### 2. Compilar y flashear

```powershell
cd E:\Code\Projects\pp-proyecto-riesgo-final\esp32_fisico
.\build.ps1 -Upload
```

El script:
1. Compila el sketch
2. Detecta automáticamente el puerto USB (COM3, COM5, etc.)
3. Flashea el firmware

### 3. Ver el Serial Monitor

Opción A — desde PowerShell:
```powershell
.\build.ps1 -Monitor
```

Opción B — desde VSCode:
- Abrir `esp32_fisico.code-workspace`
- Click en el ícono de Arduino (panel lateral)
- Seleccionar puerto COM
- Click "Serial Monitor" (Ctrl+Shift+M)

### 4. Lo que verás en el Serial Monitor

```
+--------------------------------------------------------------+
|  SISTEMA DE RIEGO -- ESP32_FISICO_01              |
+--------------------------------------------------------------+
|  Hora:        05/07/2026 14:35:22              |
|  WiFi:        OK (-45 dBm)                     |
|  Backend:     OK (ultimo HTTP=201)             |
+--------------------------------------------------------------+
|  Humedad suelo:   62.3 %                       |
|  Temperatura:     27.0 C                       |
|  Humedad aire:    62.0 %                       |
|  Hora del dia:    14:00                        |
|  Mes:             7                            |
+--------------------------------------------------------------+
|  DECISION:    REGAR       (fuente: edge_ai)   |
+--------------------------------------------------------------+
```

### 5. Probar el override desde el dashboard

1. Abre http://localhost:3000/control
2. Click "Forzar ON"
3. En 10 segundos, el ESP32 recibe el comando
4. El Serial Monitor mostrará:
   ```
   |  DECISION:    REGAR       (fuente: override)   |
   |  OVERRIDE:    activo (comando=1, src=manual)    |
   ```

## Configuración

`src/secrets.h`:
```cpp
#define WIFI_SSID     "Note 14"
#define WIFI_PASSWORD "idiomas123"
#define CONVEX_URL    "https://capable-tortoise-595.convex.site"
#define NODE_ID       "ESP32_FISICO_01"
```

Para cambiar, edita `secrets.h` y vuelve a `.\build.ps1 -Upload`.

## Diferencias con la simulación Wokwi

| Aspecto | Wokwi (sim) | Físico (real) |
|---|---|---|
| LCD | Sí (20x4) | No (solo Serial) |
| DHT22 | Simulado | No usa (datos aleatorios) |
| Potenciómetro | Simula humedad | No usa (datos aleatorios) |
| Relé + actuadores | Simulado | No (solo "imprime" si regó) |
| Tareas FreeRTOS | Sí (HTTP en core 0) | No (HTTP en el loop) |
| LCD instantáneo | Sí | No aplica (no hay LCD) |
| Conexión WiFi | Wokwi-GUEST simulada | "Note 14" real |
| Backend | Mismo Convex | Mismo Convex |

Ambos aparecen en el mismo dashboard con `node_id` diferente.
