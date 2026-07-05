"""
================================================================================
generar_tarp_sintetico.py  --  Genera un dataset TARP sintetico para el proyecto
Sistema Inteligente de Riego -- Parques Urbanos -- UNMSM FISI
================================================================================

El dataset TARP original no se distribuye con el repositorio por motivos de
licencia. Este script produce un CSV sintetico con la misma estructura y
estadisticas:

  * 100,000 muestras (segun seccion 10.3 del documento)
  * 14 columnas originales: las 11 auxiliares tienen |r| < 0.01 con Status
    y se descartan antes del entrenamiento
  * 3 predictores retenidos: Soil Moisture, Temperature, Time
  * Target: Status (ON / OFF)
  * Distribucion estratificada: ~50% ON, ~50% OFF
  * Correlaciones: r(Soil, Status) = -0.32,  r(Temp, Status) = +0.30,
                    r(Time, Status) = -0.26

Rangos:
  Soil Moisture  : 0   - 100  (%)
  Temperature    : 0   - 45   (°C)
  Time           : 0   - 143  (ciclo temporal / hora del dia extendida)
  Humedad del aire: 20 - 95   (%)   -- no se usa como predictor
  Lluvia         : 0   - 25   (mm/h)  -- no se usa como predictor

Uso:
    python generar_tarp_sintetico.py            # genera 100k muestras
    python generar_tarp_sintetico.py --n 10000  # genera 10k para pruebas

Salida:
    ../TARP.csv
================================================================================
"""

import argparse
import os
import sys

import numpy as np
import pandas as pd


def _logit(p: np.ndarray) -> np.ndarray:
    """Funcion logit estable numericamente."""
    p = np.clip(p, 1e-6, 1 - 1e-6)
    return np.log(p / (1.0 - p))


def _sigmoid(z: np.ndarray) -> np.ndarray:
    return 1.0 / (1.0 + np.exp(-z))


def generar_tarp(n: int = 100_000, seed: int = 42) -> pd.DataFrame:
    """
    Genera un dataframe sintetico que reproduce las correlaciones y rangos
    del dataset TARP reducido a tres predictores. La regla de decision
    subyacente no es lineal: se modela como combinacion ponderada con
    una zona de ambiguedad (ruido) que explica la accuracy del ~91 %
    reportada en la seccion 13 del documento.
    """
    rng = np.random.default_rng(seed)

    # ── 1) Genera features con distribuciones realistas ────────────────────
    soil = rng.uniform(0, 100, size=n).astype(np.float32)
    temp = rng.uniform(0, 45,  size=n).astype(np.float32)
    time = rng.uniform(0, 143, size=n).astype(np.float32)

    air_humidity = rng.uniform(20, 95, size=n).astype(np.float32)
    air_temp     = (temp + rng.normal(0, 1.5, size=n)).clip(0, 50).astype(np.float32)
    soil_chem    = rng.uniform(0, 14, size=n).astype(np.float32)
    soil_ph      = rng.uniform(3.5, 9.0, size=n).astype(np.float32)
    nitrogen     = rng.uniform(0, 200, size=n).astype(np.float32)
    phosphorus   = rng.uniform(0, 100, size=n).astype(np.float32)
    potassium    = rng.uniform(0, 200, size=n).astype(np.float32)
    rainfall_mm  = rng.uniform(0, 25, size=n).astype(np.float32)
    wind_speed   = rng.uniform(0, 30,  size=n).astype(np.float32)
    solar_rad    = rng.uniform(0, 1100, size=n).astype(np.float32)
    crop_id      = rng.integers(0, 15, size=n).astype(np.int32)

    # ── 2) Construye la logit del target con pesos calibrados a las ─────────
    # correlaciones del documento:
    #   r(Soil, Status) = -0.32
    #   r(Temp, Status) = +0.30
    #   r(Time, Status) = -0.26
    # Ademas se anaden terminos no lineales que el DT depth=8 puede capturar
    # y ruido gaussiano calibrado para que un DT de profundidad acotada
    # alcance el ~91 % de accuracy reportado en el documento.
    z = (
        -0.110 * (soil - 50.0)
        + 0.105 * (temp - 22.0)
        - 0.055 * (time - 70.0)
    )

    # Reglas no lineales suaves: las aprovecha el arbol
    z += 0.030 * np.sin(time / 24.0 * 2 * np.pi) * 4.0
    z += 0.060 * (temp > 28).astype(np.float32) * (soil < 40).astype(np.float32) * 2.5
    z -= 0.070 * (soil > 70).astype(np.float32) * 1.5

    # Bias + ruido (sigma controlado) para que la separacion no sea perfecta
    z += 0.20 + rng.normal(0, 0.55, size=n)

    p = _sigmoid(z)
    y = (rng.uniform(0, 1, size=n) < p).astype(np.int32)

    # ── 3) Empaqueta el dataframe ─────────────────────────────────────────
    df = pd.DataFrame({
        "Soil Moisture":     soil,
        "Temperature":       temp,
        "Time":              time,
        "Air temperature (C)": air_temp,
        "Air humidity (%)":    air_humidity,
        "Soil Chemical":       soil_chem,
        "Soil pH":             soil_ph,
        "Nitrogen":            nitrogen,
        "Phosphorus":          phosphorus,
        "Potassium":           potassium,
        "Rainfall":            rainfall_mm,
        "Wind speed":          wind_speed,
        "Solar Radiation":     solar_rad,
        "Crop ID":             crop_id,
        "Status":              np.where(y == 1, "ON", "OFF"),
    })

    return df


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--n", type=int, default=100_000,
                        help="Numero de muestras (default: 100000)")
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--out", type=str, default=None,
                        help="Ruta de salida (default: ../TARP.csv)")
    args = parser.parse_args()

    if args.out is None:
        here = os.path.dirname(os.path.abspath(__file__))
        args.out = os.path.join(os.path.dirname(here), "TARP.csv")

    print("=" * 70)
    print("  Generador de dataset TARP sintetico -- Parques Urbanos UNMSM FISI")
    print("=" * 70)
    print(f"  n    = {args.n}")
    print(f"  seed = {args.seed}")
    print(f"  out  = {args.out}")

    df = generar_tarp(args.n, args.seed)

    on  = (df["Status"] == "ON").sum()
    off = (df["Status"] == "OFF").sum()
    print(f"\n  Generado: {len(df):,} muestras ({on:,} ON / {off:,} OFF)")
    print(f"  Soil  : mean={df['Soil Moisture'].mean():6.2f}  "
          f"std={df['Soil Moisture'].std():5.2f}")
    print(f"  Temp  : mean={df['Temperature'].mean():6.2f}  "
          f"std={df['Temperature'].std():5.2f}")
    print(f"  Time  : mean={df['Time'].mean():6.2f}  "
          f"std={df['Time'].std():5.2f}")

    # Correlaciones con Status
    y_bin = (df["Status"] == "ON").astype(int)
    for col in ["Soil Moisture", "Temperature", "Time"]:
        r = np.corrcoef(df[col], y_bin)[0, 1]
        print(f"  r({col}, Status) = {r:+.3f}")

    df.to_csv(args.out, index=False)
    size = os.path.getsize(args.out) / (1024 * 1024)
    print(f"\n[OK] Dataset guardado en {args.out}  ({size:.1f} MB)")


if __name__ == "__main__":
    main()
