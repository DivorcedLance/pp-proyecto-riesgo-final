# Data Mining — ParqueRiego Cono Sur

Pipeline de minería de datos y entrenamiento de modelos para el sistema de riego inteligente.

## Resumen

| | |
|---|---|
| **Caso de uso** | Predecir si conviene regar un parque urbano en el Cono Sur de Lima |
| **Tipo de problema** | Clasificación binaria |
| **Target** | `should_irrigate` ∈ {0, 1} |
| **Dataset** | Sintético calibrado a Lima (FAO-56 + SENAMHI) |
| **Muestras** | 100 000 |
| **Modelo edge** | Decision Tree (depth=12) — **99.90% accuracy, 99.77% F1, 7.0 KB en C** |
| **Generado** | Julio 2026 |

## Estructura

```
data_mining/
├── scripts/                            # Scripts ejecutables
│   ├── generar_dataset.py              # Genera dataset sintético calibrado a Lima
│   ├── validar_dataset.py              # Análisis de calidad (nulos, correlaciones, rangos)
│   ├── eda.py                          # 6 gráficos EDA
│   ├── entrenar_modelos.py             # 29 modelos comparados
│   ├── exportar_a_c.py                 # DT/ensembles → header C optimizado
│   └── grafico_comparativa.py          # 2 gráficos de comparativa
│
├── datasets/
│   ├── raw/                            # Vacío (no se commitea)
│   ├── processed/
│   │   └── parque_riego.csv            # 100k muestras, 7 cols
│   └── INVESTIGACION_DATASETS.md       # Por qué dataset sintético
│
├── models/
│   ├── modelo_edge.pkl                 # Modelo sklearn (DT depth=12)
│   └── modelo_edge.h                   # Header C para ESP32 (7.0 KB, 100% parity)
│
├── reports/                            # Outputs visuales
│   ├── 01_target_distribucion.png
│   ├── 02_features_distribucion.png
│   ├── 03_correlaciones.png
│   ├── 04_tasa_regar.png
│   ├── 05_features_vs_target.png
│   ├── 06_pairplot.png
│   ├── 07_comparativa_modelos.png
│   ├── 08_tradeoff_accuracy_size.png
│   ├── comparativa_modelos.csv
│   └── comparativa_modelos.json
│
├── notebooks/                          # Jupyter (a llenar después)
│
├── PROCEDIMIENTO.md                    # Paso a paso de todo el data mining
├── SENSORES.md                         # Selección de sensores + pinout + BOM
└── README.md                           # Este archivo
```

## Pipeline (ejecutable)

```bash
# 1. Activar el entorno
.venv\Scripts\Activate.ps1              # Windows
# o: source .venv/bin/activate         # Linux/Mac

# 2. Generar el dataset
python data_mining/scripts/generar_dataset.py --n 100000

# 3. Validar la calidad
python data_mining/scripts/validar_dataset.py

# 4. Generar el EDA visual (6 gráficos)
python data_mining/scripts/eda.py

# 5. Entrenar y comparar 29 modelos
python data_mining/scripts/entrenar_modelos.py

# 6. Exportar el ganador a C
python data_mining/scripts/exportar_a_c.py

# 7. Generar comparativa visual
python data_mining/scripts/grafico_comparativa.py
```

## Features del modelo (5)

| # | Feature | Rango | Origen | Correlación con target |
|---|---|---|---|---|
| 1 | `soil_moisture` | 0–100 % | Sensor capacitivo (HW-080) | **-0.462** |
| 2 | `air_temperature` | 10–35 °C | DHT22 | +0.106 |
| 3 | `air_humidity` | 30–100 % | DHT22 | -0.082 |
| 4 | `hour_of_day` | 0–23 | NTP via WiFi | +0.158 |
| 5 | `month` | 1–12 | NTP via WiFi | -0.162 |

## Comparativa de modelos (top 5)

| Modelo | Accuracy | F1 | Size (KB) | ¿Cabe en ESP32? |
|---|---|---|---|---|
| **DT_depth12** ✅ | **0.9990** | **0.9977** | **19.1 → 7.0 C** | ✅ 14% presupuesto |
| DT_unlimited | 0.9990 | 0.9978 | 21.5 | ✅ pero más grande |
| XGB_n50_d6 | 0.9995 | 0.9989 | 117.1 | ❌ excede 50 KB |
| RF_n5_d8 | 0.9965 | 0.9923 | 64.0 | ❌ excede 50 KB |
| DT_depth8 | 0.9979 | 0.9953 | 9.1 → 4.1 C | ✅ pero peor accuracy |

Ver `reports/comparativa_modelos.csv` para la tabla completa (29 modelos).

## Modelo edge seleccionado: DT_depth12

**Justificación**:
- **99.90% accuracy** — mejor resultado que cabe en ESP32.
- **7.0 KB en C** — solo 14% del presupuesto de 50 KB del flash.
- **Sin dependencias** — solo `me_predict()` con arrays estáticos en PROGMEM.
- **Explicable** — cada decisión es trazable por el árbol.
- **Compatible con inferencia offline** — el ESP32 decide sin llamar a la nube.
- **Mejora significativa sobre depth=8**: +0.11% accuracy.

## Exportación a C

El header (`data_mining/models/modelo_edge.h`) contiene:
- 5 macros `ME_*` para indexar features
- 5 arrays `static const` (feature, threshold, left, right, value)
- 1 función `me_predict_tree_0()` recursiva inline
- 1 función wrapper `me_predict(float features[5]) → int8_t`
- 100% parity con sklearn verificado en 2000 muestras aleatorias

```c
float arr[5] = {soil_moisture, air_temperature, air_humidity,
                (float)hour_of_day, (float)month};
int8_t should_irrigate = me_predict(arr);   // 0 = no regar, 1 = regar
```

## Documentación detallada

- **`PROCEDIMIENTO.md`** — paso a paso de cada fase (investigación, generación, EDA, entrenamiento, exportación)
- **`SENSORES.md`** — selección de sensores, BOM, pinout ESP32, esquema eléctrico
- **`datasets/INVESTIGACION_DATASETS.md`** — por qué dataset sintético
- **`reports/`** — 8 gráficos PNG + CSV + JSON con todas las métricas

## Próximos pasos

1. ✅ **Verificación con el usuario** (modelo + sensores)
2. ⏭️ Integrar `modelo_edge.h` en sketch.ino de Wokwi (offline-first)
3. ⏭️ Backend Convex + Next.js
4. ⏭️ Frontend
