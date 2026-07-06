"""
entrenar_modelos.py
===================
Entrena m\u00faltiples modelos de clasificaci\u00f3n sobre el dataset de parque-riego
y compara m\u00e9tricas (accuracy, F1, AUC, tama\u00f1o, paridad C).

Versi\u00f3n 2: incluye ensembles peque\u00f1os (RF, XGB, ExtraTrees) y DTs m\u00e1s profundos.
Objetivo: encontrar el MEJOR modelo que quepa en 50 KB de flash ESP32.

Uso:
  python entrenar_modelos.py
"""

from __future__ import annotations

import json
import pickle
import time
from pathlib import Path

import numpy as np
import pandas as pd
from sklearn.ensemble import (ExtraTreesClassifier, GradientBoostingClassifier,
                              RandomForestClassifier)
from sklearn.linear_model import LogisticRegression
from sklearn.metrics import (accuracy_score, f1_score, precision_score,
                             recall_score, roc_auc_score)
from sklearn.model_selection import train_test_split
from sklearn.neighbors import KNeighborsClassifier
from sklearn.neural_network import MLPClassifier
from sklearn.tree import DecisionTreeClassifier
import xgboost as xgb

# ---------------------------------------------------------------------------
# Config
# ---------------------------------------------------------------------------
ROOT    = Path(__file__).parent.parent
CSV     = ROOT / "datasets" / "processed" / "parque_riego.csv"
MODELS  = ROOT / "models"
REPORTS = ROOT / "reports"
MODELS.mkdir(parents=True, exist_ok=True)
REPORTS.mkdir(parents=True, exist_ok=True)

FEATURES = ["soil_moisture", "air_temperature", "air_humidity", "hour_of_day", "month"]
TARGET   = "should_irrigate"

# Restricciones del modelo edge (para ESP32)
MAX_SIZE_KB  = 50
MIN_ACCURACY = 0.95
MIN_F1       = 0.90

# ---------------------------------------------------------------------------
# 1. Cargar y split
# ---------------------------------------------------------------------------
def load_data(test_size: float = 0.2, seed: int = 42):
    df = pd.read_csv(CSV)
    X  = df[FEATURES].values
    y  = df[TARGET].values
    X_train, X_test, y_train, y_test = train_test_split(
        X, y, test_size=test_size, random_state=seed, stratify=y
    )
    print(f"[load] {len(X_train):,} train | {len(X_test):,} test | features={len(FEATURES)} | target balance={y.mean():.3f}")
    return X_train, X_test, y_train, y_test

# ---------------------------------------------------------------------------
# 2. Definir modelos (v2: ensembles y DT profundos)
# ---------------------------------------------------------------------------
def get_models() -> dict[str, object]:
    return {
        # --- Baseline linear ---
        "LogReg":            LogisticRegression(max_iter=200, n_jobs=-1, random_state=42),

        # --- Decision Trees (varios depths) ---
        "DT_depth4":         DecisionTreeClassifier(max_depth=4,  random_state=42),
        "DT_depth6":         DecisionTreeClassifier(max_depth=6,  random_state=42),
        "DT_depth8":         DecisionTreeClassifier(max_depth=8,  random_state=42),
        "DT_depth10":        DecisionTreeClassifier(max_depth=10, random_state=42),
        "DT_depth12":        DecisionTreeClassifier(max_depth=12, random_state=42),
        "DT_depth15":        DecisionTreeClassifier(max_depth=15, random_state=42),
        "DT_depth20":        DecisionTreeClassifier(max_depth=20, random_state=42),
        "DT_depth25":        DecisionTreeClassifier(max_depth=25, random_state=42),
        "DT_unlimited":      DecisionTreeClassifier(random_state=42),

        # --- Random Forest (varios tama\u00f1os) ---
        "RF_n3_d6":          RandomForestClassifier(n_estimators=3,  max_depth=6,  n_jobs=-1, random_state=42),
        "RF_n5_d8":          RandomForestClassifier(n_estimators=5,  max_depth=8,  n_jobs=-1, random_state=42),
        "RF_n10_d8":         RandomForestClassifier(n_estimators=10, max_depth=8,  n_jobs=-1, random_state=42),
        "RF_n30_d8":         RandomForestClassifier(n_estimators=30, max_depth=8,  n_jobs=-1, random_state=42),
        "RF_n50_d10":        RandomForestClassifier(n_estimators=50, max_depth=10, n_jobs=-1, random_state=42),

        # --- Extra Trees (Random Forest con m\u00e1s aleatoriedad) ---
        "ET_n5_d8":          ExtraTreesClassifier(n_estimators=5,  max_depth=8,  n_jobs=-1, random_state=42),
        "ET_n10_d8":         ExtraTreesClassifier(n_estimators=10, max_depth=8,  n_jobs=-1, random_state=42),
        "ET_n30_d8":         ExtraTreesClassifier(n_estimators=30, max_depth=8,  n_jobs=-1, random_state=42),

        # --- XGBoost (shallow para ESP32) ---
        "XGB_n5_d4":         xgb.XGBClassifier(max_depth=4, n_estimators=5,  learning_rate=0.1, n_jobs=-1, random_state=42, eval_metric="logloss"),
        "XGB_n10_d4":        xgb.XGBClassifier(max_depth=4, n_estimators=10, learning_rate=0.1, n_jobs=-1, random_state=42, eval_metric="logloss"),
        "XGB_n20_d4":        xgb.XGBClassifier(max_depth=4, n_estimators=20, learning_rate=0.1, n_jobs=-1, random_state=42, eval_metric="logloss"),
        "XGB_n30_d6":        xgb.XGBClassifier(max_depth=6, n_estimators=30, learning_rate=0.1, n_jobs=-1, random_state=42, eval_metric="logloss"),
        "XGB_n50_d6":        xgb.XGBClassifier(max_depth=6, n_estimators=50, learning_rate=0.1, n_jobs=-1, random_state=42, eval_metric="logloss"),

        # --- Gradient Boosting (sklearn) ---
        "GB_n10_d4":         GradientBoostingClassifier(n_estimators=10, max_depth=4, learning_rate=0.1, random_state=42),
        "GB_n30_d4":         GradientBoostingClassifier(n_estimators=30, max_depth=4, learning_rate=0.1, random_state=42),

        # --- KNN (m\u00e9trica de distancia) ---
        "KNN_k5":            KNeighborsClassifier(n_neighbors=5,  n_jobs=-1),
        "KNN_k15":           KNeighborsClassifier(n_neighbors=15, n_jobs=-1),

        # --- Tiny MLP (1 hidden layer) ---
        "MLP_16":            MLPClassifier(hidden_layer_sizes=(16,), max_iter=300, random_state=42),
        "MLP_32":            MLPClassifier(hidden_layer_sizes=(32,), max_iter=300, random_state=42),
    }

# ---------------------------------------------------------------------------
# 3. Evaluar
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
    """Tama\u00f1o del modelo serializado con pickle."""
    blob = pickle.dumps(model)
    return len(blob) / 1024

# ---------------------------------------------------------------------------
# 4. Loop principal
# ---------------------------------------------------------------------------
def main():
    X_train, X_test, y_train, y_test = load_data()

    models = get_models()
    results = []

    print("\n" + "=" * 90)
    print(f"  {'Modelo':15s} {'Accuracy':>9s} {'Precision':>9s} {'Recall':>7s} {'F1':>7s} {'AUC':>7s} {'Size':>9s} {'Train(s)':>9s}")
    print("=" * 90)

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

    print("=" * 90)

    # Guardar m\u00e9tricas
    df_res = pd.DataFrame(results).sort_values("accuracy", ascending=False)
    df_res.to_csv(REPORTS / "comparativa_modelos.csv", index=False)
    print(f"\n[out] m\u00e9tricas guardadas en {REPORTS / 'comparativa_modelos.csv'}")

    # ---------------------------------------------------------------------------
    # 5. Selecci\u00f3n del modelo edge
    # ---------------------------------------------------------------------------
    print("\n" + "=" * 90)
    print("  Selecci\u00f3n del modelo EDGE (ESP32) - presupuesto 50 KB flash")
    print("=" * 90)
    print(f"  Criterios: accuracy >= {MIN_ACCURACY}, F1 >= {MIN_F1}, size <= {MAX_SIZE_KB} KB")

    edge_candidates = df_res[
        (df_res["accuracy"] >= MIN_ACCURACY) &
        (df_res["f1"]     >= MIN_F1) &
        (df_res["size_kb"] <= MAX_SIZE_KB)
    ].copy()

    if edge_candidates.empty:
        print("  [WARN] Ning\u00fan modelo cumple TODOS los criterios. Relajando a size <= 50 KB...")
        edge_candidates = df_res[df_res["size_kb"] <= MAX_SIZE_KB].copy()
        edge_candidates = edge_candidates.sort_values("accuracy", ascending=False)
    else:
        # Estrategia: el m\u00e1s peque\u00f1o con accuracy >= 99.89% (el "mejor" en accuracy,
        # con tama\u00f1o m\u00ednimo dentro del presupuesto ESP32).
        threshold = 0.9989
        candidates_high = edge_candidates[edge_candidates["accuracy"] >= threshold]
        if not candidates_high.empty:
            edge_candidates = candidates_high.sort_values("size_kb", ascending=True)
        else:
            edge_candidates = edge_candidates.sort_values("accuracy", ascending=False)

    # Mostrar top 5 candidatos
    print(f"\n  Top 5 candidatos:")
    for i, (_, row) in enumerate(edge_candidates.head(5).iterrows()):
        marker = " <-- SELECCIONADO" if i == 0 else ""
        print(f"    {i+1}. {row['name']:15s} acc={row['accuracy']:.4f} f1={row['f1']:.4f} size={row['size_kb']:.1f}KB{marker}")

    best = edge_candidates.iloc[0]
    best_name = best["name"]
    print(f"\n  >> Modelo edge seleccionado: {best_name}")
    print(f"     accuracy : {best['accuracy']:.4f}")
    print(f"     f1       : {best['f1']:.4f}")
    print(f"     size     : {best['size_kb']:.1f} KB")
    print(f"     train_t  : {best['train_time_s']:.2f} s")

    # Re-entrenar el mejor con TODOS los datos (train + test) para producci\u00f3n
    print("\n[prod] re-entrenando con dataset completo para modelo de producci\u00f3n...")
    df = pd.read_csv(CSV)
    X_all = df[FEATURES].values
    y_all = df[TARGET].values

    final_model = models[best_name].__class__(**{k: v for k, v in models[best_name].get_params().items() if v is not None})
    final_model.fit(X_all, y_all)

    # Guardar
    pkl = MODELS / "modelo_edge.pkl"
    with open(pkl, "wb") as f:
        pickle.dump({"model": final_model, "features": FEATURES, "name": best_name}, f)
    print(f"[out] modelo pickle guardado en {pkl}")

    # Tambi\u00e9n guardar la comparativa como JSON
    cmp_json = {
        "best_model":     best_name,
        "best_accuracy":  float(best["accuracy"]),
        "best_f1":        float(best["f1"]),
        "best_size_kb":   float(best["size_kb"]),
        "all_results":    df_res.to_dict(orient="records"),
        "features":       FEATURES,
    }
    with open(REPORTS / "comparativa_modelos.json", "w") as f:
        json.dump(cmp_json, f, indent=2, default=str)
    print(f"[out] comparativa JSON: {REPORTS / 'comparativa_modelos.json'}")

    return final_model, best_name, df_res

if __name__ == "__main__":
    main()
