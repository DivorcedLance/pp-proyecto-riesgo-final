# ESP32 — Simulación Wokwi (sin LCD, sin buzzer)

Diagrama Wokwi que usa el **mismo firmware que el ESP32 físico**. Solo cambia `secrets.h` (apunta a Convex dev).

## Componentes del diagrama

| Componente | ID | Pin ESP32 | Función |
|---|---|---|---|
| **ESP32 DevKit V1** | `esp` | — | MCU |
| **Potentiometer** | `pot` | **GPIO 4** (ADC) | Simula el sensor de humedad del suelo (HW-080) |
| **DHT22** | `dht` | **GPIO 5** | Temperatura + humedad del aire |
| **Módulo relé** | `relay` | **GPIO 8** | active-LOW, controla la electroválvula |
| **LED azul** | `valve` | — | Indicador de la válvula (en serie con resistencia 330 Ω) |
| **Resistor 330 Ω** | `r1` | — | Limitador de corriente del LED |

**Sin LCD, sin buzzer** — la gestión es 100% web desde el dashboard.

> El pinout es **idéntico al ESP32 físico** (`esp32_fisico/`), así el mismo binario compila y funciona en ambos.

## Diferencias vs `esp32_fisico/`

| Campo | `esp32_fisico/` (real) | `esp32/` (Wokwi) |
|---|---|---|
| Hardware | ESP32-S3 + sensores reales | ESP32 DevKit V1 + pot/DHT22/relé/LED |
| WiFi | `Note 14` (red local) | `Wokwi-GUEST` (default de Wokwi) |
| Backend | Convex **prod** | Convex **dev** |
| `NODE_ID` | `ESP32_FISICO_01` | `ESP32_WOKWI_01` |

## Cómo usar

### 1. Compilar

```powershell
cd "E:\Code\Projects\pp-proyecto-riesgo-final\esp32"
.\build.ps1
```

### 2. Abrir en Wokwi

1. Abre <https://wokwi.com>
2. **File → Load project from file** → selecciona `diagram.json`
3. Click ▶ para iniciar la simulación
4. **Serial Monitor** (115200 baud) para ver los logs

El ESP32 simulado se conecta a `Wokwi-GUEST`, sincroniza hora con NTP, descarga schedules, envía telemetría a Convex dev y activa el relé cuando la IA lo decida.

## Estructura

```
esp32/
├── src/
│   ├── sketch.ino             # Loop principal
│   ├── sensors_sim.h/.cpp     # Generador aleatorio (modo simulación)
│   ├── real_sensors.h/.cpp    # Lectura de sensores reales
│   ├── connectivity.h/.cpp    # HTTP + logging
│   ├── device_logs.h/.cpp     # Buffer de logs
│   ├── schedules_store.h/.cpp # NVS
│   ├── secrets.h              # Credenciales Wokwi (gitignored)
│   └── secrets.h.example      # Plantilla
├── diagram.json               # Diagrama Wokwi
├── wokwi.toml                 # Config de red
├── build.ps1                  # Compilador
└── README.md                  # Este archivo
```

## Cambiar a backend de producción

Edita `src/secrets.h`:

```cpp
#define CONVEX_URL    "https://industrious-clownfish-507.convex.site"
```

Y recompila con `.\build.ps1`.

## Notas

- El **potenciómetro** simula el HW-080: girándolo cambiás la "humedad del suelo" que ve la IA.
- El **DHT22** muestra T/HR del aire. La temperatura se puede ajustar en el panel del componente en Wokwi.
- El **relé** tiene active-LOW (igual que el real): el ESP32 pone `LOW` en GPIO 8 para activarlo.
- El **LED azul** representa la electroválvula: se enciende cuando el relé cierra el circuito.
