"""
validar_dataset.py
==================
Análisis rápido de calidad del dataset generado:
  - Distribución de cada feature
  - Correlaciones con el target
  - Valores faltantes / nulos
  - Rangos y outliers
"""

import sys
from pathlib import Path

import numpy as np
import pandas as pd

ROOT = Path(__file__).parent.parent
CSV  = ROOT / "datasets" / "processed" / "parque_riego.csv"

df = pd.read_csv(CSV)

print("=" * 70)
print(f"  Dataset: {CSV.name}")
print(f"  Shape  : {df.shape}")
print("=" * 70)

# Nulos
print("\n--- Valores nulos ---")
print(df.isnull().sum())

# Distribución del target
print("\n--- Distribución del target ---")
print(df["should_irrigate"].value_counts().to_string())
pct = df["should_irrigate"].mean() * 100
print(f"  positivos: {pct:.2f}%")

# Estadísticas
print("\n--- Estadísticas por feature ---")
print(df.describe().to_string())

# Correlaciones con target
print("\n--- Correlación con should_irrigate (Pearson) ---")
features = ["soil_moisture", "air_temperature", "air_humidity", "hour_of_day", "month", "rainfall_24h"]
for f in features:
    corr = df[f].corr(df["should_irrigate"])
    direction = "+" if corr > 0 else "-"
    bar = "#" * int(abs(corr) * 50)
    print(f"  {f:20s} {corr:+.3f}  {direction}  {bar}")

# Tasa de positivos por rango de humedad del suelo
print("\n--- Tasa de 'regar' por rango de humedad del suelo ---")
df["sm_bin"] = pd.cut(df["soil_moisture"], bins=[0, 20, 30, 40, 50, 60, 70, 80, 100])
print(df.groupby("sm_bin", observed=True)["should_irrigate"].agg(["mean", "count"]).to_string())

# Tasa de positivos por mes
print("\n--- Tasa de 'regar' por mes ---")
print(df.groupby("month")["should_irrigate"].agg(["mean", "count"]).to_string())

# Tasa de positivos por hora
print("\n--- Tasa de 'regar' por hora del día ---")
print(df.groupby("hour_of_day")["should_irrigate"].mean().to_string())

print("\n" + "=" * 70)
print("OK - dataset validado")
print("=" * 70)
