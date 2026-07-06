# ESP32 — Edge Device

Documentación completa del firmware del ESP32, los componentes físicos para implementación en el parque, el diagrama de conexión detallado y la simulación en Wokwi.

![Diagrama de conexión](esp32/wiring-diagram.svg)

## Tabla de contenidos

1. [Visión general](#visión-general)
2. [Firmware](#firmware)
3. [Componentes físicos (BOM)](#componentes-físicos-bom)
4. [Diagrama de conexión detallado](#diagrama-de-conexión-detallado)
5. [Pinout ESP32-S3](#pinout-esp32-s3)
6. [Implementación en el parque](#implementación-en-el-parque)
7. [Calibración](#calibración)
8. [Simulación Wokwi](#simulación-wokwi)
9. [Modos de operación](#modos-de-operación)
10. [Troubleshooting](#troubleshooting)

---

## Visión general

El ESP32 es el **cerebro del sistema en el borde**. Ejecuta un Decision Tree de profundidad 12 (7 KB en flash) y decide en milisegundos si abrir la válvula, **sin depender de internet**.

- **MCU**: ESP32-S3 Dev Module.
- **IA**: `data_mining/models/modelo_edge.h` (7 KB en PROGMEM).
- **Sensores**: humedad de suelo, temperatura/HR del aire, lluvia.
- **Actuador**: módulo relé → electroválvula solenoide 12V DC.
- **Comunicación**: WiFi + HTTP contra Convex.
- **Persistencia**: NVS (Non-Volatile Storage) para schedules.

```
   Sensores ──▶ ESP32 ──▶ Relé ──▶ Válvula
                 │
                 │ HTTP (WiFi)
                 ▼
              Convex ──▶ Vercel (UI)
```

---

## Firmware

### Estructura del código

```
esp32_fisico/src/
├── sketch.ino             # Loop principal (v3: modo dual, sin LED)
├── sensors_sim.h/.cpp     # Generador de datos aleatorios (modo simulación)
├── real_sensors.h/.cpp    # Lectura de sensores físicos (modo real)
├── connectivity.h/.cpp    # HTTP GET/POST + logging automático
├── device_logs.h/.cpp     # Buffer circular de 40 logs
├── schedules_store.h/.cpp # Persistencia en NVS
├── secrets.h              # Credenciales reales (gitignored)
└── secrets.h.example      # Plantilla de credenciales
```

### Modo dual

```cpp
// Cada 60 s sincroniza con /device-config
DeviceConfig cfg;
if (getDeviceConfig(cfg)) {
    simulation_mode = cfg.simulation_mode;
}

// Cada 5 s lee sensores según el modo
if (simulation_mode) {
    sensorsSimGetFeatures(features);    // datos aleatorios
} else {
    realSensorsGetFeatures(features);   // ADC + DHT + digital
}

// Decide
int8_t signal = me_predict(features);   // 0 = no regar, 1 = regar
```

### Periodos de operación

| Acción | Cada |
|---|---|
| Lectura de sensores | **5 s** |
| Polling de `/commands` (override) | 10 s |
| Sync de `/schedules` | 30 s |
| Sync de `/device-config` | 60 s |
| Heartbeat | 60 s |
| Envío de logs | 15 s |

### Telemetría inteligente

El ESP32 solo envía lectura a `/telemetry` si **cambia significativamente**:
- `valve_decision` cambió
- `soil_moisture` cambió > 2%
- pasaron > 60 s desde la última

Esto reduce tráfico y uso de banda.

### Schedules en el ESP32

Al sincronizar desde Convex, cada `trigger` se aplana en un **schedule interno** del ESP32. Esto permite reglas complejas como *"Lun/Mié/Vie 6:00 y 18:00, 30 min cada una"*.

Persistencia en NVS:
- Namespace: `schedules`
- Keys: `data` (JSON) + `count`

El ESP32 evalúa los schedules en cada loop: si la hora actual coincide y el `days_mask` aplica, activa el relé por `duration_sec` segundos.

---

## Componentes físicos (BOM)

> **Sin pantalla LCD ni buzzer** — el sistema es 100% telegestionado desde la UI web.
>
> **Nota**: El ESP32-S3, cable USB-C y batería NO se cuentan (asumimos que ya los tienes). Para una lista detallada en Soles peruanos con links de compra, ver [`COMPRA.md`](COMPRA.md).

| # | Componente | Especificación | Cant | Precio (S/.) | Link |
|---|---|---|---|---|---|
| 1 | **HW-080 Soil Moisture v1.2** | Capacitivo, salida analógica 0–3.3V, sin corrosión | 1 | 15.00 | [intecx](https://store.intecx.com.pe/product/sensor-de-humedad-de-suelo-capacitivo-v1-2/) |
| 2 | **DHT22 (AM2302)** | Temp −40 a 80°C, HR 0–100%, OneWire, ±0.5°C | 1 | 25.00 | [electromania](https://www.electromania.pe/producto/sensor-de-temperatura-y-humedad-am2302/) |
| 3 | **YL-83 / FC-37 Rain Sensor** | Salida digital (LOW = lluvia), placa comparadora LM393 | 1 | 10.00 | [naylamp](https://naylampmechatronics.com/sensores/216-sensor-de-lluvia-y-nieve-fc-37.html) |
| 4 | **Módulo relé 5V 1 canal (active-LOW)** | Bobina 5V, contactos 10A / 250VAC | 1 | 4.00 | [electromania](https://www.electromania.pe/producto/modulo-rele-de-1-canal/) |
| 5 | **Electroválvula solenoide 12V DC 1/2"** | Normalmente cerrada (NC), 12V DC, ≥0.5A, rosca 1/2" NPT | 1 | 26.00 | [naylamp](https://naylampmechatronics.com/valvulas/975-valvula-solenoide-1p2-pulg-12vdc-bp-nc.html) |
| 6 | **Fuente de alimentación 12V DC ≥1A** | Switching, IP65, 220V AC → 12V DC | 1 | 10.00 | [naylamp](https://naylampmechatronics.com/fuentes-switching-ac-dc/831-fuente-de-alimentacion-dc-12v-1a.html) |
| 7 | **Carcasa IP65 (15×10×8 cm)** | Plástica sellada, con prensaestopas | 1 | 20.00 | [electromania](https://www.electromania.pe/producto/valvula-solenoide-12v-1-2-fpd-270a/) |
| 8 | **Protoboard Mini 170 puntos** | 35×22 mm, 2 rieles + 17×10 | 1 | 3.00 | _sin link_ |
| 9 | **Cables Dupont (M-M, M-H)** | Set de 40 cables 20cm | 1 | 10.00 | [westor](http://westor.pe/cable-para-protoboard-40-hilos-macho-macho-cp-40m-westor/) |
| 10 | **Resistor 10 kΩ 1/4W** | Pull-up del DHT22 a 3.3V | 1 | 1.50 | _sin link_ |
| 11 | **Diodo 1N4007** | Protección back-EMF del relé (si no viene integrado) | 1 | 1.50 | _sin link_ |
| 12 | **Cinta de teflón (PTFE)** | Para sellar roscas 1/2" NPT | 1 | 1.50 | _sin link_ |
| 13 | **Manguera de riego** | 1/2" o 3/4", ~3 m | 1 | 10.50 | _sin link_ |
| 14 | **Gotero regulable con estaca** | Caudal 0-70 L/h | 1 | 2.50 | _sin link_ |
| 15 | **Prensaestopas IP65 PG7 (×4)** | Para cables 3-6.5 mm | 1 | 1.50 | _sin link_ |
| 16 | **Tubo termocontraíble (set 5)** | 2 mm y 4 mm de diámetro | 1 | 1.00 | _sin link_ |
| 17 | **Bornera 2 polos (×2)** | Para conexiones 12V sin soldar | 1 | 1.00 | _sin link_ |
| 18 | **Conector DC jack hembra** | 5.5×2.1 mm, para la fuente 12V | 1 | 2.00 | _sin link_ |
|   | **TOTAL** |   |   | **S/. 146.00** |   |

> **Asumimos que ya tienes**: ESP32-S3 Dev Module (~$8.00), cable USB-C, batería portátil para testing.

### Componentes opcionales (mejoras futuras)

| Componente | Precio | Para qué |
|---|---|---|
| RTC DS3231 | $2 | Backup de hora si WiFi cae |
| Panel solar 5V 1W + batería LiPo 3.7V 2000mAh | $8 | Operación sin red eléctrica |
| Sensor de presión de agua | $3 | Detectar tuberías rotas |

---

## Diagrama de conexión detallado

### Vista general

```
                                       ┌────────────────────────┐
                                       │   Nube                  │
                                       │   Convex HTTP           │
                                       │   (prod: industrious-   │
                                       │    clownfish-507)       │
                                       └──────────┬─────────────┘
                                                  │ WiFi
                                                  │
   ┌────────────┐    ┌──────────────┐    ┌────────┴───────┐    ┌──────────────┐
   │  HW-080    │    │  DHT22       │    │   ESP32-S3     │    │  Módulo Relé │
   │  Soil      │───▶│  Temp + HR   │───▶│                │───▶│  (active-LOW)│
   │  Moisture  │ G4 │  OneWire     │ G5 │                │ G8 │              │
   └────────────┘    └──────────────┘    │  GPIO 4, 5, 6, │    └──────┬───────┘
                                         │       8        │           │
   ┌────────────┐                       │                │           │ COM
   │  YL-83     │──────────────────────▶│  4 MB flash    │           │
   │  Lluvia    │ G6 (digital)          │  512 KB RAM    │      ┌────┴────┐
   └────────────┘                       │  WiFi 2.4 GHz  │      │  Relé   │
                                        │                │      └────┬────┘
                                        │  modelo_edge.h │           │ NO
                                        │  (DT 7 KB)     │           │
                                        └───────┬────────┘           │
                                                │ 5V                 │ 12V
                                                ▼                    ▼
                                       ┌────────────────┐    ┌──────────────────┐
                                       │  Módulo Relé   │    │  Electroválvula  │
                                       │  (alimentación)│    │  12V DC solenoide│
                                       │  5V DC bobina  │    │  1/2" NPT        │
                                       └────────────────┘    └──────────────────┘
                                                                   │ 12V
                                                                   ▼
                                       ┌────────────────┐
                                       │  Fuente 12V DC │
                                       │  ≥1A externa   │──── GND común ────▶ GND ESP32
                                       └────────────────┘
```

### Esquema eléctrico (texto)

```
                              3.3V ──┬──────────────────────┐
                                     │                      │
                                ┌────┴────┐            ┌────┴────┐
                                │  DHT22  │            │  HW-080 │
                                │  VCC    │            │  VCC    │
                                │  (pin1) │            │  (pin1) │
                                └────┬────┘            └────┬────┘
                                     │                      │
                                ┌────┴────┐                 │ AOUT
                                │  DATA   │                 │
                                │  (pin2) │                 │
                                └────┬────┘                 │
                                     │ 10 kΩ                │
                                     ├──┬─────▶ GPIO 5      │
                                     │  │                   │
                              GND ───┴──┴─── GND ──────────┴── AOUT ──▶ GPIO 4

                              YL-83 Rain:  VCC → 3.3V
                                            GND → GND
                                            DO  → GPIO 6 (input pullup)


                              Módulo Relé: VCC → 5V (del ESP o VIN)
                                            GND → GND (compartido)
                                            IN  → GPIO 8
                                            COM ← +12V (de la fuente)
                                            NO  ──▶ + de la válvula

                              Fuente 12V DC:
                                • +12V ──┬──▶ Relé (COM)
                                │        └──▶ (conmutado a la válvula vía NO)
                                • GND  ──┬──▶ GND del ESP32
                                         ├──▶ GND del relé
                                         └──▶ − de la válvula

                              ⚠️  El GND de la fuente 12V DEBE estar
                                  unido al GND del ESP32 (tierra común).
```

### Dimensiones físicas (caja IP65 sugerida)

```
   ┌──────────────────────────────────┐
   │  Carcasa IP65 (15×10×8 cm)       │
   │                                  │
   │  ┌──────────┐  ┌────────────┐     │
   │  │ ESP32-S3 │  │ Módulo Relé│     │
   │  │          │  │            │     │
   │  │ USB ─────│  │  12V IN ───│─────┼──▶  Prensaestopa 1
   │  │          │  │  VÁLVULA ──│─────┼──▶  Prensaestopa 2
   │  └──────────┘  └────────────┘     │
   │                                  │
   │  ┌────────────────────────────┐  │
   │  │ Protoboard (DHT22, HW-080) │  │
   │  └────────────────────────────┘  │
   │                                  │
   └──────────────────────────────────┘
   Prensaestopa 3: cable de sensor suelo
   Prensaestopa 4: cable de sensor lluvia
```

---

## Pinout ESP32-S3

| Sensor / Actuador | Pin | Tipo | Notas |
|---|---|---|---|
| **HW-080** Soil Moisture AOUT | **GPIO 4** (ADC1_CH3) | ADC | 0–3.3V → calibrar |
| **DHT22** DATA | **GPIO 5** | OneWire | Resistor 10 kΩ pull-up a 3.3V |
| **YL-83** Rain Sensor DO | **GPIO 6** | Digital (input) | `INPUT_PULLUP`; LOW = lluvia |
| **Relé** IN | **GPIO 8** | Digital (output) | `LOW` activa el relé (active-LOW) |

**Sin asignar** (disponibles para futuro): GPIO 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, ...

---

## Implementación en el parque

### Paso a paso

#### 1. Comprar componentes

Ver [BOM](#componentes-físicos-bom). Sugerencias:
- **AliExpress**: HW-080, DHT22, YL-83, módulo relé, ESP32-S3.
- **MercadoLibre** (Perú): electroválvula 12V, fuente 12V, carcasa IP65, conectores.
- **Tiendas locales**: cables, resistor, protoboard.

#### 2. Cablear en protoboard

Sigue el [esquema eléctrico](#esquema-eléctrico-texto). Recomendaciones:
- Soldar el resistor 10 kΩ al DHT22 (DATA → 3.3V).
- Usar cables Dupont largos (≥30 cm) para los sensores externos.
- Conectar la electroválvula con cable de 2 hilos (≥0.5 mm²).

#### 3. Configurar credenciales

Copia `secrets.h.example` → `secrets.h` y completa con tus valores:

```cpp
#define WIFI_SSID     "Tu_WiFi_del_parque"
#define WIFI_PASSWORD "tu_clave_wifi"
#define CONVEX_URL    "https://industrious-clownfish-507.convex.site"
#define NODE_ID       "ESP32_ParqueCentral_01"
#define FIRMWARE_VERSION  "v1.0.0"
```

#### 4. Compilar y flashear

```powershell
cd "E:\Code\Projects\pp-proyecto-riesgo-final\esp32_fisico"
.\build.ps1 -Upload -Monitor
```

Si tu placa usa otro FQBN, edita `build.ps1` línea 33 (`esp32:esp32:esp32s3`).

#### 5. Montaje en el parque

- Instalar la **caja IP65** a la sombra, cerca de la válvula.
- El **HW-080** se entierra a ~10 cm de profundidad, junto a la raíz de la planta.
- El **DHT22** se monta en la caja IP65 con ventilación (no al sol directo).
- El **YL-83** se monta en un lugar expuesto a la lluvia, con la placa sensor mirando arriba.
- La **electroválvula** se instala en serie con la tubería de riego 1/2".
- La **fuente 12V** se conecta a 220V (conexión por electricista matriculado).

#### 6. Verificación end-to-end

Tras el primer boot:

1. **Serial Monitor** (115200 baud) debería mostrar:
   ```
   [SENS] sensores reales inicializados
   [WIFI] conectado: 192.168.x.x
   [NTP] hora sincronizada
   [DEC] NO REGAR | motivo: edge_ai | MOI: 35.2% | T: 22.1C | H: 14:00 | M:7
   [SCH] intentando descargar de Convex...
   [CONF] simulation_mode=false
   [LOGS] enviando 5 logs al backend
   ```

2. **Dashboard** (`https://parque-riego.vercel.app`):
   - El nodo aparece en la lista en ≤ 60 s.
   - Tab **Live** muestra lecturas actualizándose.
   - Tab **Debug** muestra logs en vivo.

3. **Pruebas de la válvula**:
   - Click "Cambiar a SIMULACIÓN" en Debug (para que el ESP32 genere datos).
   - En la tab **Automatización**, click "ON 1h" → la válvula debe abrirse (escucharás el "click" del relé y verás el LED azul encenderse en Wokwi).
   - Cancelar override.

---

## Calibración

### Sensor de humedad de suelo (HW-080)

Ajustar las constantes en `esp32_fisico/src/real_sensors.cpp`:

```cpp
constexpr float SOIL_DRY_VOLTS  = 3.0f;   // aire       → 0%
constexpr float SOIL_WET_VOLTS  = 1.0f;   // sumergido  → 100%
```

Procedimiento:

1. Con multímetro, medir voltaje en **AOUT** del HW-080 con el sensor **al aire** (seco).
2. Anotar como `SOIL_DRY_VOLTS` (típicamente 2.8–3.2 V).
3. Sumergir el sensor en agua hasta la mitad, medir voltaje.
4. Anotar como `SOIL_WET_VOLTS` (típicamente 1.0–1.5 V).
5. Actualizar las constantes y recompilar.

### Sensor de lluvia (YL-83)

El módulo trae un **potenciómetro de sensibilidad**. Girar hasta que el LED cambie de estado cuando se aplica una gota de agua al sensor.

### DHT22

No requiere calibración. Tiene ±0.5°C de precisión de fábrica.

---

## Simulación Wokwi

`esp32/` contiene un diagrama Wokwi que **replica el hardware real** (sin LCD, sin buzzer). Usa el **mismo firmware** que `esp32_fisico/` — solo cambia `secrets.h`.

### Componentes simulados

| Componente en Wokwi | Simula al componente real | Pin ESP32 | Cómo ajustarlo en Wokwi |
|---|---|---|---|
| **ESP32 DevKit V1** | ESP32-S3 Dev Module | — | — |
| **Potenciómetro** | HW-080 Soil Moisture (ADC) | **GPIO 4** | Click derecho → "value" (0.0–1.0 = seco→mojado) |
| **DHT22** | DHT22 (T + HR) | **GPIO 5** | Click en el componente → ajustar T (°C) y HR (%) |
| **Módulo relé** | Módulo relé 5V active-LOW | **GPIO 8** | Se activa cuando GPIO 8 = LOW |
| **LED azul** + resistor 330 Ω | Indicador de electroválvula | — | Brilla cuando el relé cierra el circuito |

> El potenciómetro simula el sensor de suelo: en `real_sensors.cpp`, GPIO 4 lee un voltaje analógico (0–3.3 V) que se mapea a humedad (0–100 %). Girando el knob en Wokwi cambias el voltaje y por tanto la humedad que ve la IA.

> El sensor de lluvia YL-83 (GPIO 6) **no se simula en Wokwi** — la simulación siempre lee `LOW` en ese pin, lo que el código interpreta como "no está lloviendo". Si quieres simular lluvia, edita `real_sensors.cpp` para forzar `rain_detected = true`.

### Compilar y abrir

```powershell
cd "E:\Code\Projects\pp-proyecto-riesgo-final\esp32"
.\build.ps1
# 1. Abre https://wokwi.com
# 2. File → Load project from file → selecciona esp32/diagram.json
# 3. Click ▶ para iniciar la simulación
# 4. Abre el Serial Monitor (115200)
```

El ESP32 simulado se conecta a `Wokwi-GUEST`, descarga schedules, envía telemetría a **Convex dev** y activa el relé cuando la IA lo decida.

### Diferencias vs el ESP32 físico

| Campo | `esp32_fisico/` (real) | `esp32/` (Wokwi) |
|---|---|---|
| Placa | ESP32-S3 Dev Module | ESP32 DevKit V1 (Wokwi solo soporta este) |
| Sensor suelo | HW-080 (ADC) | Potenciómetro (simula el ADC) |
| Sensor lluvia | YL-83 (digital) | no simulado (siempre `LOW`) |
| WiFi | `Note 14` | `Wokwi-GUEST` |
| Backend | Convex **prod** | Convex **dev** |
| `NODE_ID` | `ESP32_FISICO_01` | `ESP32_WOKWI_01` |

El código fuente (`src/`) es idéntico — solo cambia `secrets.h`.

---

## Modos de operación

| Modo | `simulation_mode` | Datos | Uso |
|---|---|---|---|
| **Real** (default) | `false` | ADC GPIO 4 + DHT GPIO 5 + rain GPIO 6 | Producción |
| **Simulación** | `true` | `sensors_sim.h` (aleatorio realista) | Demo / pruebas |

**Cambiar de modo desde la UI**:

1. Abrir dashboard → click en el nodo → tab **Debug**.
2. Click en **"Cambiar a SIMULACIÓN"** (o **"Cambiar a REAL"**).
3. El ESP32 lo aplica en ≤ 60 s.

> El modo simulación **no usa hardware**: el ESP32 genera datos aleatorios pero realistas (humedad 30-70%, temp 18-28°C, etc.).

---

## Troubleshooting

| Problema | Solución |
|---|---|
| ESP32 no se conecta a WiFi | Verificar SSID/clave en `secrets.h`. Acercar al router. |
| Relé no activa | Verificar que el relé es **active-LOW** (algunos son active-HIGH). Cambiar `digitalWrite(GPIO_8, LOW)` por `HIGH` si es necesario. |
| Válvula no abre | Verificar 12V en la válvula. Compartir GND entre fuente 12V y ESP32. |
| Lecturas de suelo siempre 0% o 100% | Recalibrar `SOIL_DRY_VOLTS` y `SOIL_WET_VOLTS`. |
| DHT22 devuelve NaN | Resistor 10 kΩ mal conectado o suelto. |
| HTTP requests fallan | Verificar `CONVEX_URL` (debe terminar en `.convex.site`). |
| NTP no sincroniza | UDP 123 puede estar bloqueado en la red. Agregar más servidores NTP en el código. |
| ESP32 rebootea al activar relé | Fuente 5V insuficiente. Usar fuente de ≥1A y agregar capacitor 100 µF en VCC. |

---

## Recursos

- **Datasheet ESP32-S3**: <https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf>
- **HW-080**: búsqueda en AliExpress "Capacitive Soil Moisture v1.2"
- **DHT22**: <https://www.sparkfun.com/datasheets/Sensors/Temperature/DHT22.pdf>
- **YL-83**: búsqueda en AliExpress "Rain Drops Sensor YL-83"
- **Modelo Edge IA**: `../data_mining/models/modelo_edge.h`
