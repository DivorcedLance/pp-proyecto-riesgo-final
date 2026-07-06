# Procedimiento de Data Mining — ParqueRiego Cono Sur

Registro paso a paso de todo lo realizado en el pipeline de data mining.

---

## Fase 0: Investigación de datasets

**Fecha**: 2026-07-04

**Búsqueda realizada**:
- UCI ML Repository (`irrigation`, `soil moisture`, `agriculture`)
- Kaggle (`smart irrigation`, `precision agriculture`, `soil moisture`)
- SENAMHI (Perú) — datos hidrometeorológicos
- Google Scholar — papers recientes (2025-2026)

**Hallazgos**:
- ❌ No existe dataset público específico para **riego de parques urbanos de Lima**.
- ❌ Kaggle bloquea webfetch (no accesible directamente).
- ✅ UCI "Algerian Forest Fires" (no es de riego).
- ✅ SENAMHI tiene datos meteorológicos para calibrar (no de parques urbanos directamente).
- ✅ Papers confirman: **ESP32 + Decision Tree** es la opción dominante en edge AI.

**Decisión**: generar **dataset sintético calibrado** a Lima con física FAO-56.

**Documento**: `data_mining/datasets/INVESTIGACION_DATASETS.md`

---

## Fase 1: Definición de la casuística

**Fecha**: 2026-07-04

**Problema**:
- **Tipo**: clasificación binaria (`should_irrigate` ∈ {0, 1})
- **Contexto**: parques urbanos del Cono Sur de Lima
- **Restricción**: el modelo debe correr en ESP32 (≤ 50 KB de flash)

**Features (5 entradas)**:
1. `soil_moisture` (%) — variable más importante
2. `air_temperature` (°C)
3. `air_humidity` (%)
4. `hour_of_day` (0–23)
5. `month` (1–12)

**Origen de las features**:
- 1, 2, 3 → sensores físicos (DHT22 + soil capacitivo)
- 4, 5 → NTP (ESP32 vía WiFi)

**Decisión del usuario**: ✅ clasificación binaria, ✅ 5 features, ❌ RTC innecesario (NTP), 100k muestras.

---

## Fase 2: Generación del dataset sintético

**Fecha**: 2026-07-04
**Script**: `data_mining/scripts/generar_dataset.py`

**Parámetros calibrados a Lima**:
- ETo mensual SENAMHI (mm/día): 2.1 (jul) — 5.3 (feb)
- Kc césped FAO-56: 0.78
- Precipitación mensual: 0.5 — 3.0 mm/mes (desierto costero)
- Patrones horarios: temperatura pico 14:00, humedad valle 14:00

**Reglas de target (label)**:
- `should_irrigate = 1` si:
  - Hora permitida (5-10h o 17-22h) Y humedad suelo < umbral_estacional Y lluvia_24h < 3mm
  - O bien: ola de calor (T > 27°C) Y suelo < 60% Y hora 5-10h
- `should_irrigate = 0` si:
  - Suelo > 78% (saturación)
  - O lluvia > 5mm en 24h

**Umbrales de humedad por estación**:
- Verano (12, 1, 2, 3): 45%
- Invierno (6, 7, 8, 9): 30%
- Otoño/primavera: 38%

**Resultado**:
- 100 000 muestras generadas
- 22.5% positivas, 77.5% negativas
- Distribuciones suaves y físicamente coherentes

---

## Fase 3: EDA (Análisis Exploratorio)

**Fecha**: 2026-07-04
**Script**: `data_mining/scripts/eda.py`
**Output**: 6 gráficos en `data_mining/reports/`

**Correlaciones con target (Pearson)**:

| Feature | Correlación | Dirección |
|---|---|---|
| `soil_moisture` | -0.462 | ⬇️ más humedad = menos riego |
| `air_temperature` | +0.106 | ⬆️ más calor = más riego |
| `air_humidity` | -0.082 | ⬇️ más humedad ambiente = menos riego |
| `hour_of_day` | +0.158 | ⬆️ horarios permitidos = más riego |
| `month` | -0.162 | ⬇️ invierno (húmedo) = menos riego |

**Validación de coherencia física**: ✅ todas las correlaciones tienen la dirección esperada.

**Tasa de "regar"**:
- Por humedad del suelo: < 30% suelo → ~50% riega, > 50% suelo → 0% riega
- Por mes: verano 46% riega, invierno 2% riega
- Por hora: 5-10h y 17-22h sí riega, resto 0% (regla horaria)

---

## Fase 4: Preprocesamiento

**Decisión**: no requiere preprocesamiento complejo.

- ✅ Sin valores nulos
- ✅ Sin outliers significativos
- ✅ Features numéricas continuas (no requieren encoding)
- ✅ Sin necesidad de normalización (DT no lo requiere)
- ✅ Features temporales categóricas (hour, month) ya están como enteros

---

## Fase 5: Entrenamiento y selección de modelos

**Fecha**: 2026-07-04
**Script**: `data_mining/scripts/entrenar_modelos.py`
**Modelos evaluados**: 29 (DT, RF, ExtraTrees, XGBoost, GB, KNN, MLP, LogReg)

**Top 5 modelos (criterio: accuracy ≥ 99.89% y tamaño ≤ 50 KB)**:

| Modelo | Accuracy | F1 | Size pickle | Notas |
|---|---|---|---|---|
| **DT_depth12** ✅ | **0.9990** | **0.9977** | **19.1 KB** | **Modelo edge seleccionado** |
| DT_unlimited | 0.9990 | 0.9978 | 21.5 KB | Marginalmente más grande |
| DT_depth15 | 0.9990 | 0.9978 | 21.5 KB | Igual a unlimited |
| DT_depth20 | 0.9990 | 0.9978 | 21.5 KB | Idem |
| DT_depth25 | 0.9990 | 0.9978 | 21.5 KB | Idem |

**Por qué DT_depth12 (no XGBoost, no RF)**:
- XGB_n50_d6: 99.95% acc pero **117.1 KB** → no cabe en 50 KB
- RF_n5_d8: 99.65% acc con **64.0 KB** → no cabe
- DT_depth12: **99.90% acc con 19.1 KB** → el mejor trade-off
- Es un solo árbol, exportable trivialmente a C, 0 dependencias

**Métricas del modelo seleccionado**:
- Accuracy: **0.9990** (99.90%)
- Precision: 0.9980
- Recall: 0.9973
- F1: 0.9977
- AUC-ROC: 0.999

---

## Fase 6: Exportación a C

**Fecha**: 2026-07-04
**Script**: `data_mining/scripts/exportar_a_c.py`
**Output**: `data_mining/models/modelo_edge.h`

**Características del header generado**:
- 7 169 bytes (7.0 KB)
- 14% del presupuesto ESP32 (50 KB)
- 100% parity con sklearn (verificado en 2000 muestras)
- Tablas planas en PROGMEM (ahorra RAM)
- 1 función `me_predict_tree_0()` recursiva inline
- 1 función wrapper `me_predict()` 

**Optimizaciones**:
- `int8_t` para features y valores (mínimo espacio)
- `int16_t` para índices de nodos (caben 32 767 nodos)
- `float` para thresholds (4 bytes vs 8 de double)
- Función `inline` para evitar overhead de llamada

---

## Fase 7: Validación y gráficos

**Fecha**: 2026-07-04
**Script**: `data_mining/scripts/grafico_comparativa.py`
**Output**: 2 gráficos + 1 CSV + 1 JSON en `data_mining/reports/`

**Gráficos generados**:
- `07_comparativa_modelos.png` — bar chart de accuracy por modelo
- `08_tradeoff_accuracy_size.png` — scatter accuracy vs size (log scale)
- `comparativa_modelos.csv` — tabla completa con todas las métricas
- `comparativa_modelos.json` — resumen con best model + todos los resultados

---

## Resumen ejecutivo

| | |
|---|---|
| **Modelo final** | Decision Tree depth=12 |
| **Accuracy** | 99.90% |
| **F1** | 99.77% |
| **Tamaño flash ESP32** | 7.0 KB (14% del presupuesto) |
| **Parity sklearn ↔ C** | 100% |
| **Features** | 5 (3 de sensores + 2 de NTP) |
| **Sensores** | 3 (DHT22, Soil capacitivo, sin RTC) |
| **BOM total** | $28 USD |

---

## Fase 8: Integración en Wokwi + ESP32 (offline-first)

**Fecha**: 2026-07-04
**Carpeta**: `esp32/`

### Arquitectura de la aplicación

```
esp32/src/
├── sketch.ino        # 13 líneas: wrapper que delega a app.cpp
├── app.h / app.cpp   # 200 líneas: setup(), loop(), estado global
├── sensors.h / .cpp  # DHT22 + soil capacitivo + NTP
├── actuators.h / .cpp # Relé + LED + buzzer
├── lcd_display.h/.cpp # LCD 20x4 (solo Wokwi, NO en BOM real)
├── connectivity.h/.cpp # HTTP client a Convex (NUEVO desde cero)
├── modelo_edge.h     # DT(12) exportado a C (7.0 KB)
├── secrets.h         # Credenciales (generado por build.ps1)
└── secrets.h.example # Plantilla
```

### Decisiones clave

1. **Reuso parcial del reference**:
   - ✅ Diagrama Wokwi (`diagram.json`) — 9 partes, conexiones idénticas
   - ✅ Patrón de LCD con cache anti-parpadeo (`lcdLast[4][21]`)
   - ✅ Librerías (DHT22, LiquidCrystal, WiFi, HTTPClient, ArduinoJson)
   - ❌ Lógica de comunicación con backend — reescrita desde cero para Convex

2. **Modularización**:
   - El sketch.ino original era 1 archivo de 507 líneas. Ahora es 1 wrapper de 13 líneas + 6 módulos.
   - Cada módulo tiene su `.h` (interfaz) y `.cpp` (implementación).
   - `app.cpp` orquesta todo: lee sensores → ejecuta IA → aplica al relé → reporta.

3. **Telemetría inteligente** (cambio clave):
   - **Antes**: POST cada 5s sin filtrar (~17 280 POSTs/día).
   - **Ahora**: POST solo si (cambio de válvula) O (humedad cambió > 2%) O (> 30s desde último). Resultado: ~50-200 POSTs/día.

4. **NTP reemplazó al RTC**:
   - El ESP32 se sincroniza con `pool.ntp.org` al arrancar.
   - `sensorsGetFeatures()` retorna `hour` y `month` desde NTP.
   - Si NTP falla, fallback al tiempo desde boot (con flag `ntp_synced = false`).

5. **LCD solo en simulación**:
   - El usuario confirmó que el LCD es solo para Wokwi, no en BOM real ($28 sin LCD).
   - El código del LCD está en `lcd_display.cpp` separado para excluirlo fácilmente en producción.

### Compilación

**Resultado**:
```
[build] OK -- artefactos generados:
  ELF  : esp32/build/staging.ino.elf
  BIN  : esp32/build/staging.ino.bin
  Flash: 1 074 194 bytes (81% de 1 310 720 disponibles)
  RAM  : 49 096 bytes (14% de 327 680)
  Errores: 0
```

### Patrón de URL configurable

`build.ps1` lee `convex_url.txt` (1 línea) y lo inyecta en `secrets.h`. El patrón es idéntico al `tunnel.txt` del reference pero apunta a Convex en vez de Flask+localtunnel.

### Diferencias con reference

| Aspecto | Reference (viejo) | Rework (nuevo) |
|---|---|---|
| Backend | Flask + Firebase | Convex |
| Modelo | DT(8) — 4.1 KB | **DT(12) — 7.0 KB** |
| Features | 3 | **5** |
| HTTP client | Acoplado en sketch.ino | Módulo `connectivity.cpp` |
| Telemetría | 5s sin filtrar | Inteligente (cambios/30s) |
| Latencia comandos | 3s | 10s |
| Modularización | 1 archivo 507 líneas | 6 módulos especializados |

**Próximo paso**: Backend Convex + Next.js.
