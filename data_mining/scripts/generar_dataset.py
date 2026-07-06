"""
generar_dataset.py
===================
Genera un dataset sintético de RIEGO DE PARQUES URBANOS calibrado a las
condiciones climáticas del Cono Sur de Lima, Perú.

Bases teóricas:
  - FAO-56 Penman-Monteith (ETo - evapotranspiración de referencia)
  - Kc para césped de parques (FAO-56 Tabla 12)
  - Balance hídrico horario del suelo
  - Datos meteorológicos típicos de Lima (SENAMHI)

Features (entrada):
  - soil_moisture  : humedad volumétrica del suelo (%)
  - air_temperature: temperatura del aire (°C)
  - air_humidity   : humedad relativa del aire (%)
  - hour_of_day    : hora (0-23)
  - month          : mes (1-12)

Target (etiqueta):
  - should_irrigate: 1 si conviene regar, 0 si no (clasificación binaria)

Uso:
  python generar_dataset.py --n 100000 --out ../datasets/processed/parque_riego.csv
"""

from __future__ import annotations

import argparse
import os
from pathlib import Path

import numpy as np
import pandas as pd

# ============================================================================
#  Parámetros físicos calibrados a Lima - Cono Sur
# ============================================================================

# ETo promedio mensual (mm/día) en Lima Metropolitana (SENAMHI 1991-2020)
# Referencia: https://www.senamhi.gob.pe
ETO_MENSUAL = {
    1:  5.0,   # enero (verano)
    2:  5.3,   # febrero (verano, más caluroso)
    3:  4.8,
    4:  3.9,   # otoño
    5:  2.9,
    6:  2.3,   # invierno
    7:  2.1,   # invierno (más frío, garúas)
    8:  2.3,
    9:  2.7,
    10: 3.3,
    11: 3.8,
    12: 4.5,   # primavera
}

# Kc (coeficiente de cultivo) para césped de parque, FAO-56 Tabla 12
# Césped frío (festuca): Kc_mid ≈ 0.80
# Césped cálido (bermuda): Kc_mid ≈ 0.75
# Usamos promedio 0.78
KC_CESPED_MID = 0.78

# Precipitación promedio mensual (mm/mes) en Cono Sur
# Lima es desértica: casi todo en invierno (garúas)
PRECIPITACION_MENSUAL = {
    1:  1.0,
    2:  1.5,
    3:  1.0,
    4:  0.5,
    5:  0.5,
    6:  2.0,   # inicio de garúas
    7:  3.0,   # garúas
    8:  3.0,   # garúas
    9:  2.5,   # garúas
    10: 1.0,
    11: 0.5,
    12: 0.5,
}

# Distribución horaria de temperatura (relativa al promedio diario)
# 0 = noche profunda, 1 = máxima a las 14:00
def patron_temperatura_horaria(hour: int) -> float:
    """Devuelve un factor [0.7, 1.15] según la hora del día."""
    return 0.7 + 0.45 * np.sin(np.pi * (hour - 6) / 12) if 6 <= hour <= 18 else 0.75

# Distribución horaria de humedad relativa (inversa a temperatura)
def patron_humedad_horaria(hour: int) -> float:
    """Humedad relativa más alta de noche (garúa) y más baja al mediodía."""
    return 0.85 + 0.15 * np.sin(np.pi * (hour - 6) / 12 + np.pi) if 6 <= hour <= 18 else 0.95

# Factor de demanda hídrica por hora (ETc se concentra de día)
# 0 de noche, 1.5 al mediodía
def factor_etc_horario(hour: int) -> float:
    if 22 <= hour or hour < 5:
        return 0.05  # noche, casi nada
    if 5 <= hour < 8:
        return 0.6   # amanecer
    if 8 <= hour < 11:
        return 1.2   # mañana
    if 11 <= hour < 15:
        return 1.5   # mediodía
    if 15 <= hour < 18:
        return 1.3   # tarde
    if 18 <= hour < 22:
        return 0.4   # atardecer/noche temprana
    return 0.05

# Ruido de sensores (desviación estándar gaussiana)
RUIDO_SENSORES = {
    "soil_moisture": 2.5,   # ±2.5% (sensor capacitivo promedio)
    "air_temperature": 0.5,  # ±0.5°C (DHT22)
    "air_humidity": 2.0,     # ±2% (DHT22)
}

# ============================================================================
#  Generador de muestras
# ============================================================================

def generar_muestra(rng: np.random.Generator) -> dict:
    """Genera UNA muestra sintética con física + ruido."""
    # --- 1. Condiciones temporales ---
    month = rng.integers(1, 13)
    hour  = rng.integers(0, 24)

    # --- 2. Condiciones climáticas del mes ---
    eto_dia          = ETO_MENSUAL[month]
    precipitacion_mes = PRECIPITACION_MENSUAL[month]

    # ETc del día: ETo × Kc (mm/día)
    etc_dia = eto_dia * KC_CESPED_MID

    # ETc de esta hora específica (mm/hora)
    etc_hora = etc_dia * factor_etc_horario(hour) / 24

    # --- 3. Temperatura y humedad (con patrón diario + ruido) ---
    # Temperatura base del mes (°C) en Lima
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

    # --- 4. Lluvia reciente ---
    # Probabilidad de que haya llovido en las últimas 24h depende del mes
    prob_lluvia_24h = precipitacion_mes / 30 / 5  # heurística
    if rng.random() < prob_lluvia_24h:
        rainfall_24h = rng.exponential(2.0)  # mm
    else:
        rainfall_24h = 0.0
    rainfall_24h = min(rainfall_24h, 15)

    # --- 5. Humedad del suelo (estado actual) ---
    # Modelamos el balance hídrico de las últimas 24h con depleción diaria.
    # ETc del día anterior × factor de "hace cuánto se regó" → depleción
    # Sumamos lluvia reciente como input positivo.
    # El suelo parte de un "estado base" que varía con la estación.
    # Base más baja en verano (parques secos), más alta en invierno (garúas).

    # Estado base por estación (volumetric %)
    if month in (12, 1, 2, 3):  # verano: suelo muy seco
        base_mean, base_std = 28, 12
    elif month in (6, 7, 8, 9):  # invierno: húmedo
        base_mean, base_std = 55, 15
    else:  # otoño/primavera
        base_mean, base_std = 42, 14

    soil_moisture = rng.normal(base_mean, base_std)

    # Lluvia reciente sube humedad (1 mm ≈ +1.5% humedad)
    soil_moisture += rainfall_24h * 1.5

    # Ruido del sensor
    soil_moisture += rng.normal(0, RUIDO_SENSORES["soil_moisture"])

    # Clip a rango físico
    soil_moisture = float(np.clip(soil_moisture, 5, 95))

    # --- 6. Decisión de riego (target) ---
    # Reglas heurísticas basadas en FAO-56 + conocimiento de parques urbanos.
    # Objetivo: distribución del target ~ 35-45% positivos (realista: se riega
    # seguido en parques sin lluvia natural).
    should_irrigate = 0

    # Rangos horarios permitidos (evitar mediodía por evaporación y noche por heladas)
    hora_permitida = (5 <= hour <= 10) or (17 <= hour <= 22)

    # Umbral dinámico: por debajo de este %, conviene regar
    if month in (12, 1, 2, 3):      # verano (seco, caluroso)
        umbral_seco = 45
    elif month in (6, 7, 8, 9):     # invierno (húmedo, garúas)
        umbral_seco = 30
    else:                            # otoño / primavera
        umbral_seco = 38

    # Regla principal: hora OK + suelo seco + sin lluvia reciente
    if hora_permitida and soil_moisture < umbral_seco and rainfall_24h < 3.0:
        should_irrigate = 1

    # Ola de calor: si temp > 27 y suelo < 60, regar en horario matutino
    if air_temperature > 27 and soil_moisture < 60 and 5 <= hour <= 10:
        should_irrigate = 1

    # Saturación: nunca regar
    if soil_moisture > 78:
        should_irrigate = 0

    # Lluvia fuerte reciente: no regar
    if rainfall_24h > 5.0:
        should_irrigate = 0

    return {
        "soil_moisture":    round(soil_moisture, 2),
        "air_temperature":  round(air_temperature, 2),
        "air_humidity":     round(air_humidity, 2),
        "hour_of_day":      int(hour),
        "month":            int(month),
        "rainfall_24h":     round(rainfall_24h, 2),  # se conserva en dataset pero no se usa en modelo
        "should_irrigate":  int(should_irrigate),
    }


def generar_dataset(n: int = 100_000, seed: int = 42) -> pd.DataFrame:
    """Genera el dataset completo."""
    rng = np.random.default_rng(seed)
    print(f"[gen] generando {n:,} muestras...")
    rows = [generar_muestra(rng) for _ in range(n)]
    df = pd.DataFrame(rows)

    # Distribución del target
    pos = df["should_irrigate"].sum()
    pct = pos / n * 100
    print(f"[gen] target distribution: {pos:,} positivos ({pct:.1f}%) / {n - pos:,} negativos ({100 - pct:.1f}%)")
    return df


def main():
    ap = argparse.ArgumentParser(description="Genera dataset sintético de parque-riego Lima")
    ap.add_argument("--n", type=int, default=100_000, help="número de muestras")
    ap.add_argument("--seed", type=int, default=42, help="semilla aleatoria")
    ap.add_argument("--out", type=Path, default=Path(__file__).parent.parent / "datasets" / "processed" / "parque_riego.csv")
    args = ap.parse_args()

    df = generar_dataset(n=args.n, seed=args.seed)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    df.to_csv(args.out, index=False)
    print(f"[gen] guardado en {args.out}")
    print(f"[gen] shape: {df.shape}")
    print(f"[gen] primeras filas:")
    print(df.head())
    print(f"[gen] estadísticas:")
    print(df.describe())


if __name__ == "__main__":
    main()
