"""
data_mining_2.py
================
Data Mining 2 - Modelo de decision de riego con sensor de LLUVIA.

Basado en datos de Convex (martes, 7 horas de datos).
Features:
  - soil_moisture  : humedad del suelo (%)
  - air_temperature: temperatura del aire (C)
  - air_humidity   : humedad relativa del aire (%)
  - rain           : sensor de lluvia (0=sin lluvia, 1=lluvia detectada)

Target:
  - should_irrigate: 1=regar, 0=no regar

Uso:
  python data_mining_2.py
  python data_mining_2.py --n 50000 --source convex --convex-url https://xxx.convex.site
"""

from __future__ import annotations

import argparse
import json
import pickle
import time
from pathlib import Path
from datetime import datetime, timedelta

import numpy as np
import pandas as pd
from sklearn.ensemble import (ExtraTreesClassifier, GradientBoostingClassifier,
                              RandomForestClassifier)
from sklearn.linear_model import LogisticRegression
from sklearn.metrics import (accuracy_score, f1_score, precision_score,
                             recall_score, roc_auc_score, classification_report,
                             confusion_matrix)
from sklearn.model_selection import train_test_split, cross_val_score
from sklearn.neighbors import KNeighborsClassifier
from sklearn.neural_network import MLPClassifier
from sklearn.tree import DecisionTreeClassifier
import xgboost as xgb

# ---------------------------------------------------------------------------
# Config
# ---------------------------------------------------------------------------
ROOT    = Path(__file__).parent.parent
MODELS  = ROOT / "models"
REPORTS = ROOT / "reports"
DATASETS = ROOT / "datasets" / "processed"
MODELS.mkdir(parents=True, exist_ok=True)
REPORTS.mkdir(parents=True, exist_ok=True)
DATASETS.mkdir(parents=True, exist_ok=True)

FEATURES = ["soil_moisture", "air_temperature", "air_humidity", "rain"]
TARGET   = "should_irrigate"

# Restricciones del modelo edge (ESP32)
MAX_SIZE_KB  = 50
MIN_ACCURACY = 0.90
MIN_F1       = 0.85

# ---------------------------------------------------------------------------
# 1. Generar dataset sintetico con rain (calibrado a Lima, martes 7h)
# ---------------------------------------------------------------------------
# Parametros fisicos calibrados a Lima - Cono Sur
ETO_MENSUAL = {
    1: 5.0, 2: 5.3, 3: 4.8, 4: 3.9, 5: 2.9, 6: 2.3,
    7: 2.1, 8: 2.3, 9: 2.7, 10: 3.3, 11: 3.8, 12: 4.5,
}
KC_CESPED_MID = 0.78
PRECIPITACION_MENSUAL = {
    1: 1.0, 2: 1.5, 3: 1.0, 4: 0.5, 5: 0.5, 6: 2.0,
    7: 3.0, 8: 3.0, 9: 2.5, 10: 1.0, 11: 0.5, 12: 0.5,
}

def patron_temperatura_horaria(hour: int) -> float:
    return 0.7 + 0.45 * np.sin(np.pi * (hour - 6) / 12) if 6 <= hour <= 18 else 0.75

def patron_humedad_horaria(hour: int) -> float:
    return 0.85 + 0.15 * np.sin(np.pi * (hour - 6) / 12 + np.pi) if 6 <= hour <= 18 else 0.95

def factor_etc_horario(hour: int) -> float:
    if 22 <= hour or hour < 5:  return 0.05
    if 5 <= hour < 8:  return 0.6
    if 8 <= hour < 11: return 1.2
    if 11 <= hour < 15: return 1.5
    if 15 <= hour < 18: return 1.3
    if 18 <= hour < 22: return 0.4
    return 0.05

RUIDO_SENSORES = {
    "soil_moisture": 2.5,
    "air_temperature": 0.5,
    "air_humidity": 2.0,
}

def generar_muestra(rng: np.random.Generator) -> dict:
    """Genera UNA muestra sintetica con 4 features: sensores + lluvia."""
    month = rng.integers(1, 13)
    hour  = rng.integers(0, 24)

    eto_dia = ETO_MENSUAL[month]
    precipitacion_mes = PRECIPITACION_MENSUAL[month]

    temp_base_mes = {
        1: 23, 2: 24, 3: 23, 4: 21, 5: 19, 6: 17,
        7: 16, 8: 16, 9: 17, 10: 18, 11: 20, 12: 22,
    }[month]

    air_temperature = temp_base_mes * patron_temperatura_horaria(hour) + rng.normal(0, RUIDO_SENSORES["air_temperature"])
    air_temperature = np.clip(air_temperature, 10, 35)

    hum_base_mes = {
        1: 80, 2: 78, 3: 80, 4: 82, 5: 85, 6: 88,
        7: 90, 8: 89, 9: 87, 10: 85, 11: 82, 12: 81,
    }[month]

    air_humidity = hum_base_mes * patron_humedad_horaria(hour) + rng.normal(0, RUIDO_SENSORES["air_humidity"])
    air_humidity = np.clip(air_humidity, 30, 100)

    # --- Sensor de lluvia (digital: 0 o 1) ---
    prob_lluvia = precipitacion_mes / 30 / 5
    rain = 1 if rng.random() < prob_lluvia else 0

    # --- Humedad del suelo ---
    if month in (12, 1, 2, 3):
        base_mean, base_std = 28, 12
    elif month in (6, 7, 8, 9):
        base_mean, base_std = 55, 15
    else:
        base_mean, base_std = 42, 14

    soil_moisture = rng.normal(base_mean, base_std)
    # Lluvia sube humedad del suelo
    if rain:
        soil_moisture += rng.uniform(8, 20)
    soil_moisture += rng.normal(0, RUIDO_SENSORES["soil_moisture"])
    soil_moisture = float(np.clip(soil_moisture, 5, 95))

    # --- Decision de riego ---
    should_irrigate = 0
    hora_permitida = (5 <= hour <= 10) or (17 <= hour <= 22)

    if month in (12, 1, 2, 3):
        umbral_seco = 45
    elif month in (6, 7, 8, 9):
        umbral_seco = 30
    else:
        umbral_seco = 38

    # Regla principal: hora OK + suelo seco + SIN lluvia
    if hora_permitida and soil_moisture < umbral_seco and rain == 0:
        should_irrigate = 1

    # Ola de calor: temp alta + suelo seco + manana
    if air_temperature > 27 and soil_moisture < 60 and 5 <= hour <= 10:
        should_irrigate = 1

    # Saturacion: nunca regar
    if soil_moisture > 78:
        should_irrigate = 0

    # Lluvia activa: no regar (esta lloviendo ahora)
    if rain == 1:
        should_irrigate = 0

    return {
        "soil_moisture":   round(soil_moisture, 2),
        "air_temperature": round(air_temperature, 2),
        "air_humidity":    round(air_humidity, 2),
        "rain":            int(rain),
        "hour_of_day":     int(hour),
        "month":           int(month),
        "should_irrigate": int(should_irrigate),
    }


def generar_dataset_sintetico(n: int = 100_000, seed: int = 42) -> pd.DataFrame:
    """Genera dataset sintetico completo con rain."""
    rng = np.random.default_rng(seed)
    print(f"[gen] generando {n:,} muestras sinteticas...")
    rows = [generar_muestra(rng) for _ in range(n)]
    df = pd.DataFrame(rows)
    pos = df["should_irrigate"].sum()
    pct = pos / n * 100
    print(f"[gen] target: {pos:,} positivos ({pct:.1f}%) / {n - pos:,} negativos ({100 - pct:.1f}%)")
    return df


# ---------------------------------------------------------------------------
# 2. Fetch datos de Convex (martes, 7 horas)
# ---------------------------------------------------------------------------
def fetch_convex_data(convex_url: str, api_key: str = None) -> pd.DataFrame | None:
    """
    Fetch telemetry data from Convex REST API.
    Filtra por martes (weekday=1) y ventana de 7 horas.
    """
    try:
        import requests
    except ImportError:
        print("[fetch] 'requests' no instalado. Instala con: pip install requests")
        return None

    headers = {"Content-Type": "application/json"}
    if api_key:
        headers["Authorization"] = f"Bearer {api_key}"

    # Query Convex via REST API
    query_payload = {
        "path": "queries:getRecentTelemetry",
        "args": {"limit": 10000},
    }

    try:
        resp = requests.post(
            f"{convex_url}/api/query",
            json=query_payload,
            headers=headers,
            timeout=30,
        )
        resp.raise_for_status()
        data = resp.json()
    except Exception as e:
        print(f"[fetch] error al conectar con Convex: {e}")
        return None

    if not data or "value" not in data:
        print("[fetch] respuesta vacia de Convex")
        return None

    rows = data["value"]
    if not rows:
        print("[fetch] sin datos en Convex")
        return None

    df = pd.DataFrame(rows)
    print(f"[fetch] {len(df)} registros obtenidos de Convex")

    # Filtrar por martes (weekday=1 en Python: 0=lun, 1=mar, ...)
    if "timestamp" in df.columns:
        df["datetime"] = pd.to_datetime(df["timestamp"], unit="ms")
        df["weekday"] = df["datetime"].dt.weekday
        df["hour"] = df["datetime"].dt.hour

        # Filtrar martes
        martes = df[df["weekday"] == 1].copy()
        if martes.empty:
            print("[fetch] sin datos de martes, usando todos los datos")
            martes = df.copy()

        # Seleccionar ventana de 7 horas (5:00 - 11:59 o la mas poblada)
        hour_counts = martes["hour"].value_counts()
        best_start = hour_counts.index[0] if len(hour_counts) > 0 else 5
        ventana = martes[(martes["hour"] >= best_start) & (martes["hour"] < best_start + 7)]
        if ventana.empty:
            ventana = martes

        df = ventana
        print(f"[fetch] filtrado: {len(df)} registros de martes, {7}h ventana")

    return df


# ---------------------------------------------------------------------------
# 3. Cargar datos (sinteticos o de Convex)
# ---------------------------------------------------------------------------
def load_data(source: str = "synthetic", n: int = 100_000,
              convex_url: str = None, api_key: str = None,
              test_size: float = 0.2, seed: int = 42):
    """Carga datos desde Convex o genera sinteticos."""

    df = None

    if source == "convex" and convex_url:
        print(f"\n[load] intentando fetch desde Convex: {convex_url}")
        df = fetch_convex_data(convex_url, api_key)
        if df is not None:
            # Guardar copia local
            csv_path = DATASETS / "convex_tuesday_7h.csv"
            df.to_csv(csv_path, index=False)
            print(f"[load] datos guardados en {csv_path}")

    if df is None:
        print(f"\n[load] generando dataset sintetico ({n:,} muestras)...")
        df = generar_dataset_sintetico(n=n, seed=seed)
        csv_path = DATASETS / "datamining2_riego.csv"
        df.to_csv(csv_path, index=False)
        print(f"[load] dataset guardado en {csv_path}")

    # Asegurar que tenemos las columnas correctas
    for col in FEATURES + [TARGET]:
        if col not in df.columns:
            raise ValueError(f"Columna '{col}' no encontrada en el dataset")

    X = df[FEATURES].values
    y = df[TARGET].values

    X_train, X_test, y_train, y_test = train_test_split(
        X, y, test_size=test_size, random_state=seed, stratify=y
    )
    print(f"[load] {len(X_train):,} train | {len(X_test):,} test | features={FEATURES}")
    print(f"[load] distribucion target: {y.mean():.3f} positivos")
    return X_train, X_test, y_train, y_test, df


# ---------------------------------------------------------------------------
# 4. Definir modelos
# ---------------------------------------------------------------------------
def get_models() -> dict[str, object]:
    return {
        # --- Baseline ---
        "LogReg":            LogisticRegression(max_iter=200, n_jobs=-1, random_state=42),

        # --- Decision Trees ---
        "DT_depth4":         DecisionTreeClassifier(max_depth=4,  random_state=42),
        "DT_depth6":         DecisionTreeClassifier(max_depth=6,  random_state=42),
        "DT_depth8":         DecisionTreeClassifier(max_depth=8,  random_state=42),
        "DT_depth10":        DecisionTreeClassifier(max_depth=10, random_state=42),
        "DT_depth12":        DecisionTreeClassifier(max_depth=12, random_state=42),
        "DT_depth15":        DecisionTreeClassifier(max_depth=15, random_state=42),
        "DT_depth20":        DecisionTreeClassifier(max_depth=20, random_state=42),
        "DT_unlimited":      DecisionTreeClassifier(random_state=42),

        # --- Random Forest ---
        "RF_n5_d6":          RandomForestClassifier(n_estimators=5,  max_depth=6,  n_jobs=-1, random_state=42),
        "RF_n10_d8":         RandomForestClassifier(n_estimators=10, max_depth=8,  n_jobs=-1, random_state=42),
        "RF_n30_d8":         RandomForestClassifier(n_estimators=30, max_depth=8,  n_jobs=-1, random_state=42),

        # --- Extra Trees ---
        "ET_n5_d8":          ExtraTreesClassifier(n_estimators=5,  max_depth=8,  n_jobs=-1, random_state=42),
        "ET_n10_d8":         ExtraTreesClassifier(n_estimators=10, max_depth=8,  n_jobs=-1, random_state=42),

        # --- XGBoost ---
        "XGB_n5_d4":         xgb.XGBClassifier(max_depth=4, n_estimators=5,  learning_rate=0.1, n_jobs=-1, random_state=42, eval_metric="logloss"),
        "XGB_n10_d4":        xgb.XGBClassifier(max_depth=4, n_estimators=10, learning_rate=0.1, n_jobs=-1, random_state=42, eval_metric="logloss"),
        "XGB_n20_d4":        xgb.XGBClassifier(max_depth=4, n_estimators=20, learning_rate=0.1, n_jobs=-1, random_state=42, eval_metric="logloss"),

        # --- Gradient Boosting ---
        "GB_n10_d4":         GradientBoostingClassifier(n_estimators=10, max_depth=4, learning_rate=0.1, random_state=42),

        # --- KNN ---
        "KNN_k5":            KNeighborsClassifier(n_neighbors=5,  n_jobs=-1),
        "KNN_k15":           KNeighborsClassifier(n_neighbors=15, n_jobs=-1),

        # --- MLP ---
        "MLP_16":            MLPClassifier(hidden_layer_sizes=(16,), max_iter=300, random_state=42),
    }


# ---------------------------------------------------------------------------
# 5. Evaluar
# ---------------------------------------------------------------------------
def evaluate(model, X_test, y_test) -> dict:
    y_pred  = model.predict(X_test)
    y_proba = model.predict_proba(X_test)[:, 1] if hasattr(model, "predict_proba") else None

    metrics = {
        "accuracy":  float(accuracy_score(y_test, y_pred)),
        "precision": float(precision_score(y_test, y_pred, zero_division=0)),
        "recall":    float(recall_score(y_test, y_pred, zero_division=0)),
        "f1":        float(f1_score(y_test, y_pred, zero_division=0)),
    }
    if y_proba is not None:
        try:
            metrics["auc_roc"] = float(roc_auc_score(y_test, y_proba))
        except ValueError:
            metrics["auc_roc"] = float("nan")
    return metrics


def model_size_kb(model) -> float:
    blob = pickle.dumps(model)
    return len(blob) / 1024


# ---------------------------------------------------------------------------
# 6. Exportar a C header (ESP32)
# ---------------------------------------------------------------------------
def export_to_c_header(model, features: list[str], output_path: Path):
    """Exporta un DecisionTreeClassifier a header C para ESP32."""
    tree = model.tree_
    n_nodes = tree.node_count
    children_left  = tree.children_left
    children_right = tree.children_right
    feature        = tree.feature
    threshold      = tree.threshold
    value          = tree.value

    # Mapeo de features
    feature_map = {i: f for i, f in enumerate(features)}

    lines = []
    lines.append(f"// Auto-generado por data_mining_2.py - {datetime.now().isoformat()}")
    lines.append(f"// Features: {features}")
    lines.append(f"// Nodos: {n_nodes}, Hojas: {int((n_nodes + 1) / 2)}")
    lines.append("")
    lines.append("#ifndef MODELO_EDGE_2_H")
    lines.append("#define MODELO_EDGE_2_H")
    lines.append("")
    lines.append(f"#define ME2_NODES {n_nodes}")
    lines.append(f"#define ME2_FEATURES {len(features)}")
    lines.append("")

    # feature array
    lines.append("static const int me2_feature[ME2_NODES] = {")
    for i in range(n_nodes):
        lines.append(f"  {feature[i]},  // {'[' + feature_map.get(feature[i], '?') + ']' if feature[i] >= 0 else 'LEAF'}")
    lines.append("};")
    lines.append("")

    # threshold array
    lines.append("static const float me2_threshold[ME2_NODES] = {")
    for i in range(n_nodes):
        lines.append(f"  {threshold[i]:.6f}f,")
    lines.append("};")
    lines.append("")

    # left child
    lines.append("static const int me2_left[ME2_NODES] = {")
    for i in range(n_nodes):
        lines.append(f"  {children_left[i]},")
    lines.append("};")
    lines.append("")

    # right child
    lines.append("static const int me2_right[ME2_NODES] = {")
    for i in range(n_nodes):
        lines.append(f"  {children_right[i]},")
    lines.append("};")
    lines.append("")

    # value (clase)
    lines.append("static const int me2_value[ME2_NODES] = {")
    for i in range(n_nodes):
        class_idx = int(np.argmax(value[i]))
        lines.append(f"  {class_idx},")
    lines.append("};")
    lines.append("")

    # predict function
    lines.append("inline int me2_predict(float features[ME2_FEATURES]) {")
    lines.append("  int node = 0;")
    lines.append("  while (me2_left[node] != me2_right[node]) {")
    lines.append("    if (features[me2_feature[node]] <= me2_threshold[node])")
    lines.append("      node = me2_left[node];")
    lines.append("    else")
    lines.append("      node = me2_right[node];")
    lines.append("  }")
    lines.append("  return me2_value[node];")
    lines.append("}")
    lines.append("")
    lines.append("#endif")
    lines.append("")

    output_path.parent.mkdir(parents=True, exist_ok=True)
    with open(output_path, "w") as f:
        f.write("\n".join(lines))
    print(f"[export] modelo C exportado a {output_path} ({n_nodes} nodos)")


# ---------------------------------------------------------------------------
# 7. Main
# ---------------------------------------------------------------------------
def main():
    ap = argparse.ArgumentParser(description="DataMining 2 - Modelo con sensor de lluvia")
    ap.add_argument("--n", type=int, default=100_000, help="muestras sinteticas (si source=synthetic)")
    ap.add_argument("--source", choices=["synthetic", "convex"], default="synthetic",
                    help="fuente de datos: synthetic o convex")
    ap.add_argument("--convex-url", type=str, default=None,
                    help="URL del sitio Convex (ej: https://xxx.convex.site)")
    ap.add_argument("--convex-key", type=str, default=None,
                    help="API key de Convex (opcional)")
    ap.add_argument("--seed", type=int, default=42)
    args = ap.parse_args()

    print("=" * 70)
    print("  DataMining 2 - Modelo de Riego con Sensor de Lluvia")
    print("  Features: soil_moisture, air_temperature, air_humidity, rain")
    print("=" * 70)

    # 1. Cargar datos
    X_train, X_test, y_train, y_test, df_full = load_data(
        source=args.source, n=args.n,
        convex_url=args.convex_url, api_key=args.convex_key,
        seed=args.seed,
    )

    # 2. Entrenar modelos
    models = get_models()
    results = []

    print("\n" + "=" * 95)
    print(f"  {'Modelo':15s} {'Accuracy':>9s} {'Precision':>9s} {'Recall':>7s} {'F1':>7s} {'AUC':>7s} {'Size':>9s} {'Train(s)':>9s}")
    print("=" * 95)

    for name, model in models.items():
        t0 = time.time()
        model.fit(X_train, y_train)
        train_time = time.time() - t0

        m = evaluate(model, X_test, y_test)
        size_kb = model_size_kb(model)

        row = {"name": name, "size_kb": size_kb, "train_time_s": train_time, **m}
        results.append(row)

        auc_str = f"{m.get('auc_roc', 0):.3f}" if "auc_roc" in m else "  N/A"
        print(f"  {name:15s} {m['accuracy']:9.4f} {m['precision']:9.4f} {m['recall']:7.4f} {m['f1']:7.4f} {auc_str:>7s} {size_kb:8.1f}KB {train_time:8.2f}")

    print("=" * 95)

    # Guardar metricas
    df_res = pd.DataFrame(results).sort_values("accuracy", ascending=False)
    df_res.to_csv(REPORTS / "datamining2_comparativa.csv", index=False)
    print(f"\n[out] metricas guardadas en {REPORTS / 'datamining2_comparativa.csv'}")

    # 3. Seleccion del mejor modelo
    print("\n" + "=" * 95)
    print("  SELECCION DEL MODELO EDGE (ESP32) - 4 features con rain")
    print("=" * 95)
    print(f"  Criterios: accuracy >= {MIN_ACCURACY}, F1 >= {MIN_F1}, size <= {MAX_SIZE_KB} KB")

    edge_candidates = df_res[
        (df_res["accuracy"] >= MIN_ACCURACY) &
        (df_res["f1"]     >= MIN_F1) &
        (df_res["size_kb"] <= MAX_SIZE_KB)
    ].copy()

    if edge_candidates.empty:
        print("  [WARN] Ningun modelo cumple TODOS los criterios. Relajando...")
        edge_candidates = df_res[df_res["size_kb"] <= MAX_SIZE_KB].copy()
        edge_candidates = edge_candidates.sort_values("accuracy", ascending=False)
    else:
        threshold = 0.99
        candidates_high = edge_candidates[edge_candidates["accuracy"] >= threshold]
        if not candidates_high.empty:
            edge_candidates = candidates_high.sort_values("size_kb", ascending=True)
        else:
            edge_candidates = edge_candidates.sort_values("accuracy", ascending=False)

    print(f"\n  Top 5 candidatos:")
    for i, (_, row) in enumerate(edge_candidates.head(5).iterrows()):
        marker = " <-- SELECCIONADO" if i == 0 else ""
        print(f"    {i+1}. {row['name']:15s} acc={row['accuracy']:.4f} f1={row['f1']:.4f} size={row['size_kb']:.1f}KB{marker}")

    best = edge_candidates.iloc[0]
    best_name = best["name"]
    print(f"\n  >> Modelo seleccionado: {best_name}")
    print(f"     accuracy : {best['accuracy']:.4f}")
    print(f"     f1       : {best['f1']:.4f}")
    print(f"     size     : {best['size_kb']:.1f} KB")

    # 4. Re-entrenar con todos los datos para produccion
    print("\n[prod] re-entrenando con dataset completo...")
    X_all = df_full[FEATURES].values
    y_all = df_full[TARGET].values

    final_model = models[best_name].__class__(**{k: v for k, v in models[best_name].get_params().items() if v is not None})
    final_model.fit(X_all, y_all)

    # Cross-validation
    cv_scores = cross_val_score(final_model, X_all, y_all, cv=5, scoring="accuracy")
    print(f"[prod] 5-fold CV accuracy: {cv_scores.mean():.4f} (+/- {cv_scores.std():.4f})")

    # Reporte final
    y_pred_final = final_model.predict(X_test)
    print("\n" + "=" * 70)
    print("  REPORTE FINAL (test set)")
    print("=" * 70)
    print(classification_report(y_test, y_pred_final, target_names=["No regar", "Regar"]))

    cm = confusion_matrix(y_test, y_pred_final)
    print("  Matriz de confusion:")
    print(f"    TN={cm[0,0]:5d}  FP={cm[0,1]:5d}")
    print(f"    FN={cm[1,0]:5d}  TP={cm[1,1]:5d}")
    print("=" * 70)

    # 5. Guardar modelo
    pkl = MODELS / "modelo_edge_2.pkl"
    with open(pkl, "wb") as f:
        pickle.dump({
            "model": final_model,
            "features": FEATURES,
            "name": best_name,
            "metrics": {
                "accuracy": float(best["accuracy"]),
                "f1": float(best["f1"]),
                "cv_accuracy_mean": float(cv_scores.mean()),
                "cv_accuracy_std": float(cv_scores.std()),
            },
        }, f)
    print(f"\n[out] modelo pickle: {pkl}")

    # Exportar a C header (solo si es DecisionTree)
    if isinstance(final_model, DecisionTreeClassifier):
        c_header = MODELS / "modelo_edge_2.h"
        export_to_c_header(final_model, FEATURES, c_header)
    else:
        print(f"[export] modelo '{best_name}' no es DT, saltando exportacion C")

    # Guardar comparativa JSON
    cmp_json = {
        "datamining_version": 2,
        "features": FEATURES,
        "best_model": best_name,
        "best_accuracy": float(best["accuracy"]),
        "best_f1": float(best["f1"]),
        "cv_accuracy_mean": float(cv_scores.mean()),
        "all_results": df_res.to_dict(orient="records"),
    }
    with open(REPORTS / "datamining2_comparativa.json", "w") as f:
        json.dump(cmp_json, f, indent=2, default=str)
    print(f"[out] comparativa JSON: {REPORTS / 'datamining2_comparativa.json'}")

    print("\n" + "=" * 70)
    print("  DataMining 2 COMPLETADO")
    print("=" * 70)

    return final_model, best_name, df_res


if __name__ == "__main__":
    main()
