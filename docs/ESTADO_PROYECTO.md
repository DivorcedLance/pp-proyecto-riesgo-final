# Estado del Proyecto — ParqueRiego Cono Sur

Documento vivo que refleja lo que se ha completado y lo que sigue.

---

## ✅ FASE 0 — Setup del rework

**Estado**: COMPLETADO (2026-07-04)

- [x] Estructura nueva de directorios: `server/`, `data_mining/`, `esp32/`
- [x] Código viejo movido a `reference/pre-rework/` (preservado)
- [x] Nuevo venv Python 3.13.11 creado
- [x] Dependencias instaladas: numpy, pandas, scikit-learn, matplotlib, seaborn, jupyter, m2cgen, xgboost
- [x] `.gitignore` completo (excluye venv, datasets grandes, modelos .pkl, etc.)
- [x] `README.md` raíz con arquitectura, stack y estructura

---

## ✅ FASE 1 — Investigación de datasets

**Estado**: COMPLETADO (2026-07-04)

- [x] Búsqueda en UCI ML Repository, Kaggle, SENAMHI, Google Scholar
- [x] Decisión: dataset sintético calibrado a Lima (FAO-56 + SENAMHI)
- [x] Documento: `data_mining/datasets/INVESTIGACION_DATASETS.md`

**Conclusión clave**: No existe dataset público específico para parques urbanos de Lima. El dataset sintético calibrado es la práctica estándar (papers 2025-2026 lo usan).

---

## ✅ FASE 2 — Data Mining (modelos)

**Estado**: COMPLETADO (2026-07-04)

- [x] Dataset sintético generado: 100 000 muestras, 5 features, target binario
- [x] EDA: 6 gráficos (target, features, correlaciones, boxplots, pairplot)
- [x] 29 modelos entrenados y comparados (DT, RF, ExtraTrees, XGBoost, GB, KNN, MLP, LogReg)
- [x] Modelo seleccionado: **DT depth=12** (99.90% accuracy, 19.1 KB pickle)
- [x] Header C exportado: 7.0 KB, 100% parity con sklearn
- [x] Documentación: `data_mining/PROCEDIMIENTO.md`, `data_mining/SENSORES.md`

**Métricas finales**:
- Accuracy: **99.90%**
- F1: 99.77%
- AUC-ROC: 0.999
- Tamaño flash: 7.0 KB (14% del presupuesto ESP32)

**Procedimiento completo**: `data_mining/PROCEDIMIENTO.md`

---

## ⏸️ FASE 3 — Sensores (definición)

**Estado**: COMPLETADO (2026-07-04)

- [x] 5 features mapeadas a sensores / NTP
- [x] BOM: ESP32 + DHT22 + Soil capacitivo + relé + válvula + fuente + carcasa = **$28 USD**
- [x] Sin RTC: NTP da hora/mes por WiFi
- [x] Pinout ESP32 definido
- [x] Documento: `data_mining/SENSORES.md`

**Decisión del usuario**: clasificación binaria, 5 features, sin RTC, mejor modelo con mejora significativa.

---

## ✅ FASE 4 — Integración Wokwi + ESP32 (offline-first)

**Estado**: COMPLETADO (2026-07-04)

- [x] Diagrama Wokwi reusado del reference (mismo pinout, mismos componentes)
- [x] sketch.ino modularizado: 1 wrapper de 13 líneas + 6 módulos
- [x] `modelo_edge.h` (DT depth=12) integrado y compilando
- [x] `me_predict()` llamado desde el loop
- [x] Modo offline-first: decisiones locales, telemetría al Convex cuando hay WiFi
- [x] Telemetría inteligente: solo envía si cambia válvula o humedad > 2% o > 30s
- [x] Polling de comandos cada 10s (latencia máxima garantizada)
- [x] Heartbeat cada 60s
- [x] LCD 20x4 funcionando (solo Wokwi, excluido del BOM real)
- [x] Compilación: 81% flash, 14% RAM, 0 errores
- [x] **Wokwi extension VSCode** (workspace + tasks + settings para simulador local)

**Métricas del firmware**:
- 1 074 194 bytes de flash (81%)
- 49 096 bytes de RAM (14%)
- ~2000 líneas de C++ (modular, sin contar headers)
- 6 módulos: app, sensors, actuators, lcd_display, connectivity, modelo_edge

**Decisión del usuario**: reusar diagrama y LCD del reference, pero conectividad nueva desde cero. Simular con extensión de Wokwi para VSCode (no en el navegador).

---

## ⏭️ PRÓXIMAS FASES

### FASE 5 — Backend + BaaS (Convex)
- [ ] Convex (BaaS reactivo) en `server/convex/`
- [ ] Schema: `telemetry`, `state`, `commands`, `schedules`, `nodes`
- [ ] HTTP actions: `telemetry:ingest`, `commands:read`, `heartbeat:ingest`, `schedules:read`
- [ ] `convex.json` con config de deployment
- [ ] Tabla `nodes` para registrar cada ESP32

### FASE 6 — Frontend (Next.js)
- [ ] Next.js 14 (App Router) en `server/`
- [ ] Componentes con shadcn/ui + Tailwind + Recharts
- [ ] Dashboard con datos históricos, métricas, decisiones del edge AI
- [ ] Override manual (forzar ON/OFF de válvula)
- [ ] Schedules recurrentes (cron)
- [ ] Suscripciones reactivas a Convex (tiempo real)
- [ ] Páginas de debug del sistema (read-only)
- [ ] Optimizado para carga rápida (RSC + streaming)

### FASE 7 — Integración end-to-end
- [ ] ESP32 ↔ Convex ↔ Next.js probados en Wokwi
- [ ] Override manual se refleja en ESP32 en < 10 s
- [ ] Telemetría del ESP32 aparece en dashboard en < 5 s
- [ ] Schedules disparan acciones en ESP32

### FASE 8 — Pulido final
- [ ] Tests E2E
- [ ] Documentación de usuario
- [ ] README actualizado
- [ ] Deploy de demo

---

## Stack tecnológico final

| Capa | Tecnología | Carpeta |
|---|---|---|
| **Frontend + Backend** | Next.js 14 (App Router) | `server/` |
| **BaaS** | Convex | `server/convex/` |
| **UI** | Tailwind + shadcn/ui + Recharts | `server/components/` |
| **Edge AI** | ESP32 + C (DT depth=12) | `esp32/src/` |
| **Simulación** | Wokwi | `esp32/diagram.json` |
| **Data Mining** | Python + scikit-learn | `data_mining/` |
| **Modelo entrenado** | DT depth=12, 7.0 KB en flash | `data_mining/models/modelo_edge.h` |

## Artefactos producidos

- `data_mining/datasets/processed/parque_riego.csv` (100k muestras)
- `data_mining/models/modelo_edge.pkl` (modelo sklearn)
- `data_mining/models/modelo_edge.h` (header C para ESP32)
- `data_mining/reports/*.png` (8 gráficos)
- `data_mining/reports/comparativa_modelos.csv` (29 modelos evaluados)
- `data_mining/reports/comparativa_modelos.json` (resumen estructurado)
- `data_mining/PROCEDIMIENTO.md` (paso a paso)
- `data_mining/SENSORES.md` (BOM + pinout)
- `data_mining/README.md` (resumen)
- `data_mining/datasets/INVESTIGACION_DATASETS.md` (justificación dataset sintético)

### ESP32 (firmware)
- `esp32/src/sketch.ino` (wrapper Arduino de 13 líneas)
- `esp32/src/app.h / app.cpp` (lógica principal: setup, loop, estado)
- `esp32/src/sensors.h / .cpp` (DHT22 + soil capacitivo + NTP)
- `esp32/src/actuators.h / .cpp` (relé + LED + buzzer)
- `esp32/src/lcd_display.h / .cpp` (LCD 20x4 — solo Wokwi, fuera de BOM real)
- `esp32/src/connectivity.h / .cpp` (HTTP client a Convex — NUEVO desde cero)
- `esp32/src/modelo_edge.h` (DT(12) compilado, 7.0 KB en flash)
- `esp32/src/secrets.h.example` (plantilla de credenciales)
- `esp32/diagram.json` (Wokwi con ESP32 + DHT22 + pot + relé + LED + LCD + buzzer)
- `esp32/wokwi.toml` (config Wokwi)
- `esp32/build.ps1` (compilador PowerShell)
- `esp32/convex_url.txt` (URL de Convex, inyectada en secrets.h por build.ps1)
- `esp32/README.md` (guía de uso del firmware)
- `esp32/build/staging.ino.elf` (artefacto compilado, listo para Wokwi)
