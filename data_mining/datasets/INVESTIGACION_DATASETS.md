# Datasets investigados para Riego Inteligente — ParqueRiego Cono Sur

## Contexto: ¿Por qué un dataset sintético?

**No existe dataset público específico para riego de parques urbanos de Lima.** Los datasets disponibles están orientados a:
- Agricultura comercial (cultivos industriales)
- Investigación académica en invernadero
- Hidrología de cuencas (escala regional)

Para nuestro caso (parques urbanos, micro-clima costero de Lima), la **mejor opción es un dataset sintético calibrado con física real (FAO-56) y datos meteorológicos de SENAMHI**.

## Papers y referencias clave

| Paper | Año | Aporte |
|---|---|---|
| *Tiny Machine Learning to Tiny Deep Learning: A Survey* (Somvanshi et al., ACM Computing Surveys) | 2025 | Revisión de modelos en edge: DT, LR, NN pequeños. **DT es el rey en ESP32.** |
| *Machine Learning-Based Climate-Adaptive Smart Gardening System for Sustainable Urban Agriculture* (Sodikova) | 2025 | ESP32 + DT para smart gardening urbano |
| *Agroclimatic Sensing, Communication, and Computational Systems-Based Methods for Precision Irrigation* (Sarr et al., MDPI) | 2026 | Survey de IoT + edge + ML para riego |
| *Aqua Detection and Prediction Using IoT and Machine Learning* (Barhate et al., Springer) | 2025 | Compara DT, SVM, Naive Bayes, KNN en ESP32 |
| *From Tiny ML to Tiny DL* (Somvanshi) | 2025 | Linear, DT, single-NN son los modelos viables en edge |
| *FAO-56 Penman-Monteith* (Allen, Pereira, Raes, Smith) | 1998 | Estándar mundial para ETo (evapotranspiración) |

## Datasets públicos explorados

| Dataset | URL | Útil? | Por qué |
|---|---|---|---|
| Kaggle "Precision Agriculture Irrigation Data Set" | ❌ 404 | No | No existe con ese nombre |
| Kaggle "Soil Moisture and Temperature Data" | ❌ 404 | No | No existe |
| UCI "Wholesale customers" | https://archive.ics.uci.edu/dataset/292 | **No** | Es de marketing, no de riego |
| UCI "Algerian Forest Fires" | — | **No** | Predicción de incendios, no riego |
| UCI "Paddy Dataset" | — | **No** | Predicción de producción de arroz |
| SENAMHI (Perú) | https://www.senamhi.gob.pe | **Sí parcial** | Datos meteorológicos para calibrar nuestro sintético |

## Decisión: dataset sintético calibrado

Generaremos un dataset sintético con física real (FAO-56) + ruido de sensores + variabilidad de Lima.

### Variables de entrada (features)

| # | Feature | Sensor físico | Unidad | Rango Lima |
|---|---|---|---|---|
| 1 | `soil_moisture` | Capacitive soil sensor v1.2 | % | 5–95 |
| 2 | `air_temperature` | DHT22 / BME280 | °C | 13–28 |
| 3 | `air_humidity` | DHT22 / BME280 | % | 60–95 |
| 4 | `hour_of_day` | RTC DS3231 / NTP | hora (0–23) | 0–23 |
| 5 | `month` | RTC | mes (1–12) | 1–12 |
| 6 | `light_lux` | BH1750 | lux | 0–100k |
| 7 | `rainfall_24h` | Pluviómetro tipping bucket | mm | 0–15 |
| 8 | `days_since_last_rain` | Calculado | días | 0–90 |

### Target (label)

**Clasificación binaria**: `should_irrigate` ∈ {0, 1}

Calculado con balance hídrico FAO-56 simplificado:
- `ETc = ETo × Kc × Ks`  (demanda hídrica)
- Si `soil_moisture < depletion_threshold` → regar (1)
- Si `soil_moisture > field_capacity` → no regar (0)
- Ajuste por hora del día (no regar al mediodía, sí temprano o al atardecer)

### Tamaño y calidad

- **N muestras**: 100 000 (suficiente para entrenar y validar)
- **Train/Test split**: 80/20 estratificado
- **Realismo**: ruido gaussiano en cada sensor (σ calibrado)
- **Eventos raros**: sequías, olas de calor, garúas (Lima)
- **Ciclicidad**: hora/mes correlacionados (estacionalidad real)

### Validación cruzada

Compararemos 3 datasets sintéticos:
1. **Físico puro** (FAO-56 sin ruido) — baseline teórico
2. **Físico + ruido** (sensores reales) — más realista
3. **Físico + ruido + eventos raros** — más robusto

Los modelos se entrenarán con el #2 (balance realismo/cobertura).

## Alternativa considerada: scraping SENAMHI

**Descartada** porque:
- SENAMHI requiere registro + navegación web compleja
- Sus datos horarios están en formato no estructurado
- Generar un dataset calibrado a Lima es más rápido y documentable
- Los papers usan exactamente este approach (sintético calibrado a física)

## Conclusión

Vamos a generar el dataset sintético en `data_mining/scripts/generar_dataset.py` y documentar todo el proceso en `data_mining/notebooks/01_eda.ipynb`.
