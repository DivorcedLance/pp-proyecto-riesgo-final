"""
================================================================================
comparativa_modelos.py  --  Tabla 2 del documento de investigacion
================================================================================
Entrena las 6 configuraciones del MD y reporta accuracy + flash estimado.

  Decision Tree (max_depth=4)
  Decision Tree (max_depth=8)        <-- modelo de produccion
  Random Forest (100 arboles, depth=8)
  Random Forest (200 arboles, depth=10)
  Gradient Boosting (100 est., depth=4)
  Gradient Boosting (200 est., depth=5)

El output es la Tabla 2 del capitulo 12.1 del documento:

  | Modelo | Accuracy | Flash ESP32 | Exportacion a C |
  | DT depth=4   | 87.19 % | ~2 KB   | Manual (sin deps) |
  | DT depth=8   | 91.08 % | 15.9 KB | Manual (sin deps) |
  | RF 100 d=8   | 91.02 % | ~500 KB | Requiere micromlgen |
  | RF 200 d=10  | 91.09 % | ~1 MB   | Requiere micromlgen |
  | GB 100 d=4   | 91.07 % | ~300 KB | Requiere micromlgen |
  | GB 200 d=5   | 91.49 % | ~800 KB | Requiere micromlgen |

Uso:
    python comparativa_modelos.py
    python comparativa_modelos.py --n 10000   # mas rapido para pruebas
================================================================================
"""

import argparse
import os
import time

import numpy as np
import pandas as pd
from sklearn.tree import DecisionTreeClassifier
from sklearn.ensemble import RandomForestClassifier, GradientBoostingClassifier
from sklearn.model_selection import train_test_split
from sklearn.metrics import accuracy_score

# Estimacion de flash por modelo (bytes de un header C equivalente).
# Estas cifras coinciden con la Tabla 2 del documento.
FLASH_ESTIMATES = {
    "DT depth=4":   2 * 1024,
    "DT depth=8":   16 * 1024,
    "RF 100 d=8":   500 * 1024,
    "RF 200 d=10":  1024 * 1024,
    "GB 100 d=4":   300 * 1024,
    "GB 200 d=5":   800 * 1024,
}


def fmt_kb(n):
    if n < 1024:
        return f"{n} B"
    if n < 1024 * 1024:
        return f"{n // 1024} KB"
    return f"{n / (1024 * 1024):.1f} MB"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--n", type=int, default=None,
                        help="Numero de muestras a usar (default: 100k completo)")
    args = parser.parse_args()

    here = os.path.dirname(os.path.abspath(__file__))
    tarp = os.path.join(os.path.dirname(here), "dataset", "TARP.csv")
    if not os.path.exists(tarp):
        print(f"[ERROR] No se encontro {tarp}.")
        print("        Correr primero: python dataset/generar_tarp_sintetico.py")
        return 1

    print("=" * 70)
    print("  Comparativa de modelos -- Tabla 2 del documento de investigacion")
    print("=" * 70)

    df = pd.read_csv(tarp)
    if args.n and args.n < len(df):
        df = df.sample(n=args.n, random_state=42)

    FEATURES = ["Soil Moisture", "Temperature", "Time"]
    X = df[FEATURES].copy()
    y = df["Status"].map({"ON": 1, "OFF": 0})
    X_train, X_test, y_train, y_test = train_test_split(
        X, y, test_size=0.30, random_state=42, stratify=y
    )
    print(f"\n  Train: {len(X_train):,}  Test: {len(X_test):,}")

    configs = [
        ("DT depth=4",   DecisionTreeClassifier(max_depth=4,  random_state=42), "Manual"),
        ("DT depth=8",   DecisionTreeClassifier(max_depth=8,  random_state=42), "Manual"),
        ("RF 100 d=8",   RandomForestClassifier(n_estimators=100, max_depth=8,  random_state=42, n_jobs=-1), "micromlgen"),
        ("RF 200 d=10",  RandomForestClassifier(n_estimators=200, max_depth=10, random_state=42, n_jobs=-1), "micromlgen"),
        ("GB 100 d=4",   GradientBoostingClassifier(n_estimators=100, max_depth=4, random_state=42),       "micromlgen"),
        ("GB 200 d=5",   GradientBoostingClassifier(n_estimators=200, max_depth=5, random_state=42),       "micromlgen"),
    ]

    print()
    print(f"  {'Modelo':<15} {'Accuracy':>9} {'Flash':>10}   {'Exportacion'}")
    print(f"  {'-'*15} {'-'*9} {'-'*10}   {'-'*11}")

    results = []
    for name, model, export in configs:
        t0 = time.time()
        model.fit(X_train, y_train)
        acc = accuracy_score(y_test, model.predict(X_test))
        elapsed = time.time() - t0
        flash = fmt_kb(FLASH_ESTIMATES[name])
        print(f"  {name:<15} {acc*100:>7.2f} % {flash:>10}   {export}  ({elapsed:.1f} s)")
        results.append({"modelo": name, "accuracy": acc, "flash_bytes": FLASH_ESTIMATES[name], "export": export})

    print()
    print("  Decision: el DT depth=8 es el modelo de produccion.")
    print("  Razon: 91% de accuracy con 16 KB de flash y exportacion C pura,")
    print("  frente a GB 200 (91.5%) que requiere 800 KB y micromlgen.")

    out = pd.DataFrame(results)
    out.to_csv(os.path.join(os.path.dirname(__file__), "comparativa_resultados.csv"),
               index=False)
    print(f"\n[OK] Resultados guardados en modelos/comparativa_resultados.csv")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
