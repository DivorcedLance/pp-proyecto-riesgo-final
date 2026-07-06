# Sensores del Edge Device — ParqueRiego Cono Sur

## Selección basada en el modelo IA entrenado

El **Decision Tree (depth=12)** entrenado con `data_mining/scripts/entrenar_modelos.py` usa **5 features de entrada**. Cada feature se mapea a un sensor físico o a una fuente de datos (NTP).

## Features del modelo y su origen

| # | Feature | Rango físico | Origen | Precio (USD) | Justificación |
|---|---|---|---|---|---|
| 1 | `soil_moisture` | 0–100 % | **Capacitive Soil Moisture v1.2** (HW-080) | ~$1.50 | Sin corrosión (capacitivo). Salida analógica 0–3V. |
| 2 | `air_temperature` | 10–35 °C | **DHT22** (AM2302) | ~$2.50 | Incluye humedad relativa. ±0.5°C, OneWire. |
| 3 | `air_humidity` | 30–100 % | **DHT22** (mismo sensor) | — | Mide humedad relativa ambiente. |
| 4 | `hour_of_day` | 0–23 | **NTP via WiFi** (ESP32) | $0 | ESP32 sincroniza hora por NTP al arrancar. Sin RTC físico. |
| 5 | `month` | 1–12 | **NTP via WiFi** (ESP32) | — | Mes para capturar estacionalidad (verano/invierno). |

## Por qué NO RTC

- El ESP32 se conecta a WiFi → NTP le da hora/fecha con precisión de milisegundos.
- Un DS3231 cuesta ~$2 y requiere:
  - Cable I2C extra (SDA/SCL)
  - Batería CR2032 (reemplazo cada 1-2 años)
  - Soldar 4 conexiones más
- NTP es gratis y mantiene el tiempo con drift ~50 ms.
- Si en el futuro el dispositivo necesita operar offline sin WiFi, se puede agregar el RTC.

## Diagrama de bloques

```
                    ┌──────────────┐
                    │   DHT22      │  → air_temperature, air_humidity
                    │  (OneWire)   │
                    └──────┬───────┘
                           │
┌──────────────┐     ┌─────┴─────────┐
│  Soil        │────▶│              │     ┌─────────────────────┐
│  Moisture    │ A0  │   ESP32      │────▶│  NTP (pool.ntp.org) │  → hour, month
│  Sensor v1.2 │     │              │     │  via WiFi           │
└──────────────┘     │              │     └─────────────────────┘
                     │   4 MB flash │
                     │   520 KB RAM │     ┌──────────────┐
                     │              │◀────│ modelo_edge.h│  → DT inference
                     │              │     │  7.0 KB      │
                     │              │     └──────────────┘
                     └──┬────────┬──┘
                        │        │
                        │ GPIO   │ GPIO
                        ▼        ▼
                  ┌─────────┐  ┌─────────┐
                  │  Relé   │  │  LED    │
                  │  5V DC  │  │ status  │
                  └────┬────┘  └─────────┘
                       │
                       ▼
                 ┌──────────────┐
                 │  Válvula     │
                 │  solenoide   │
                 │  12V DC      │
                 └──────────────┘
```

## Lista de componentes (BOM)

| Componente | Cantidad | Precio unit (USD) | Total |
|---|---|---|---|
| ESP32 DevKit V1 | 1 | $5.00 | $5.00 |
| DHT22 (AM2302) | 1 | $2.50 | $2.50 |
| Capacitive Soil Moisture v1.2 | 1 | $1.50 | $1.50 |
| Módulo relé 5V (1 canal) | 1 | $1.00 | $1.00 |
| Válvula solenoide 12V DC 1/2" | 1 | $6.00 | $6.00 |
| Fuente 12V DC 1A | 1 | $5.00 | $5.00 |
| Cables Dupont, protoboard | — | $3.00 | $3.00 |
| Carcasa IP65 | 1 | $4.00 | $4.00 |
| **Total** | | | **$28.00** |

## Conexiones (pinout ESP32)

| Sensor | Pin ESP32 | Tipo | Notas |
|---|---|---|---|
| DHT22 DATA | GPIO 4 | OneWire | Resistor 10 kΩ pull-up a 3.3V |
| Soil Moisture AOUT | GPIO 34 (ADC1_CH6) | ADC | Solo lectura (pin input-only) |
| Relé IN | GPIO 5 | Digital | LOW = activar relé (active-low común) |
| LED status | GPIO 2 | Digital | HIGH = encendido (built-in LED) |
| Buzzer (opcional) | GPIO 18 | PWM | Alertas de error |

## Alimentación

- **ESP32**: 5V vía USB (dev) o VIN (producción)
- **DHT22**: 3.3V
- **Relé**: 5V (bobina), conmuta 12V
- **Válvula solenoide**: 12V DC desde fuente externa

## Sensores descartados (con justificación)

| Sensor | Razón de descarte |
|---|---|
| **DS3231 RTC** | NTP da hora/mes gratis. RTC añade costo, complejidad y mantenimiento de batería. |
| Pluviómetro | La feature `rainfall_24h` se quitó del modelo (correlación -0.029, marginal). En el futuro se puede re-introducir vía OpenWeather API en el backend. |
| BH1750 (luminosidad) | La hora del día ya captura la fase día/noche. No aporta información nueva significativa. |
| BME280 (presión) | No se correlaciona con la decisión de riego en la casuística de Lima (costa). |
| Anemómetro (viento) | La ETo incluye viento, pero su impacto en parques urbanos de Lima es despreciable. |

## Especificación de lectura

```c
typedef struct {
    float soil_moisture;     // %  [0, 100]
    float air_temperature;   // °C  [10, 35]
    float air_humidity;      // %   [30, 100]
    int   hour_of_day;       // h   [0, 23]
    int   month;             // mes [1, 12]
} edge_features_t;

int8_t predict(edge_features_t f) {
    float arr[5] = {
        f.soil_moisture, f.air_temperature, f.air_humidity,
        (float)f.hour_of_day, (float)f.month
    };
    return me_predict(arr);   // 0 = no regar, 1 = regar
}
```

## Validación

- Modelo entrenado: `data_mining/models/modelo_edge.pkl`
- Header C: `data_mining/models/modelo_edge.h` (**7.0 KB**, parity 100% con sklearn)
- Métricas test set: **accuracy 0.9990, F1 0.9977, AUC 0.999**

**Listo para verificación. Próximo paso: integración en Wokwi + ESP32 (offline-first).**
