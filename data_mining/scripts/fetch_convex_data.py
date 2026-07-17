"""
fetch_convex_data.py
====================
Exporta datos de telemetry de Convex a CSV para DataMining 2.

Filtra por:
  - Dia martes (weekday=1)
  - Ventana de 7 horas
  - Sensores: soil_moisture, air_temperature, air_humidity, rain

Uso:
  python fetch_convex_data.py --url https://xxx.convex.site
  python fetch_convex_data.py --url https://xxx.convex.site --api-key YOUR_KEY
  python fetch_convex_data.py --url https://xxx.convex.site --limit 5000
  python fetch_convex_data.py --csv ../datasets/processed/existing_data.csv
"""

from __future__ import annotations

import argparse
import csv
import json
import sys
from pathlib import Path
from datetime import datetime

try:
    import requests
    HAS_REQUESTS = True
except ImportError:
    HAS_REQUESTS = False

ROOT = Path(__file__).parent.parent
DATASETS = ROOT / "datasets" / "processed"
DATASETS.mkdir(parents=True, exist_ok=True)

FEATURES = ["soil_moisture", "air_temperature", "air_humidity", "rain"]
TARGET = "should_irrigate"


def fetch_via_http(url: str, api_key: str = None, limit: int = 10000) -> list[dict]:
    """Fetch telemetry via Convex REST API."""
    if not HAS_REQUESTS:
        print("[error] 'requests' no instalado. Ejecuta: pip install requests")
        sys.exit(1)

    headers = {"Content-Type": "application/json"}
    if api_key:
        headers["Authorization"] = f"Bearer {api_key}"

    # Convex internal query API
    payload = {
        "path": "queries:getRecentTelemetry",
        "args": {"limit": limit},
    }

    print(f"[fetch] conectando a {url}...")
    try:
        resp = requests.post(f"{url}/api/query", json=payload, headers=headers, timeout=30)
        resp.raise_for_status()
        data = resp.json()
    except requests.exceptions.ConnectionError:
        print(f"[error] no se pudo conectar a {url}")
        print("        Verifica que la URL sea correcta y que el servidor este corriendo.")
        return []
    except requests.exceptions.Timeout:
        print("[error] timeout al conectar con Convex")
        return []
    except Exception as e:
        print(f"[error] {e}")
        return []

    if "value" not in data:
        print("[error] respuesta inesperada de Convex")
        print(f"        Keys: {list(data.keys())}")
        return []

    rows = data["value"]
    print(f"[fetch] {len(rows)} registros obtenidos")
    return rows


def fetch_via_npx(url: str, limit: int = 10000) -> list[dict]:
    """Fallback: usar npx convex para query (requiere npx instalado)."""
    import subprocess
    import tempfile

    print("[fetch] intentando via npx convex...")
    try:
        result = subprocess.run(
            ["npx", "convex", "query", "queries:getRecentTelemetry:{limit: " + str(limit) + "}"],
            capture_output=True, text=True, timeout=30,
            cwd=str(ROOT.parent / "server"),
        )
        if result.returncode != 0:
            print(f"[error] npx convex fallo: {result.stderr}")
            return []
        data = json.loads(result.stdout)
        return data if isinstance(data, list) else data.get("value", [])
    except Exception as e:
        print(f"[error] npx no disponible: {e}")
        return []


def filter_tuesday_7h(rows: list[dict]) -> list[dict]:
    """Filtra registros del martes, ventana de 7 horas."""
    if not rows:
        return []

    filtered = []
    for row in rows:
        ts = row.get("timestamp", 0)
        if ts:
            dt = datetime.utcfromtimestamp(ts / 1000)
            # Martes = weekday 1
            if dt.weekday() == 1:
                # 7 horas: 5:00 - 11:59 (horario tipico de riego matutino)
                if 5 <= dt.hour <= 11:
                    filtered.append(row)

    if not filtered:
        print("[filter] sin datos de martes 5-11h, usando todos los registros")
        return rows

    print(f"[filter] {len(filtered)} registros de martes (7h) de {len(rows)} totales")
    return filtered


def normalize_and_save(rows: list[dict], output: Path, add_target: bool = True):
    """Normaliza los datos y guarda como CSV."""
    if not rows:
        print("[save] sin datos para guardar")
        return

    # Mapear campos de Convex a nuestro formato
    csv_rows = []
    for row in rows:
        csv_row = {
            "soil_moisture":   row.get("soil_moisture", 0),
            "air_temperature": row.get("air_temperature", 0),
            "air_humidity":    row.get("air_humidity", 0),
            "rain":            row.get("rain", 0),
            "hour_of_day":     row.get("hour_of_day", 0),
            "month":           row.get("month", 0),
            "node_id":         row.get("node_id", ""),
            "timestamp":       row.get("timestamp", 0),
            "source":          row.get("source", ""),
        }

        # Si hay valve_decision, usarlo como target
        if "valve_decision" in row and add_target:
            csv_row["should_irrigate"] = row["valve_decision"]

        csv_rows.append(csv_row)

    # Guardar
    output.parent.mkdir(parents=True, exist_ok=True)
    fieldnames = list(csv_rows[0].keys())
    with open(output, "w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=fieldnames)
        writer.writeheader()
        writer.writerows(csv_rows)

    print(f"[save] {len(csv_rows)} registros guardados en {output}")

    # Estadisticas
    df_imported = __import__("pandas").read_csv(output)
    print(f"\n[stats] Estadisticas del dataset exportado:")
    print(f"  Registros: {len(df_imported)}")
    print(f"  Features: {FEATURES}")
    for feat in FEATURES:
        if feat in df_imported.columns:
            print(f"  {feat:20s} min={df_imported[feat].min():.2f}  max={df_imported[feat].max():.2f}  mean={df_imported[feat].mean():.2f}")
    if "should_irrigate" in df_imported.columns:
        pos = df_imported["should_irrigate"].sum()
        print(f"  should_irrigate: {pos:.0f} positivos ({pos/len(df_imported)*100:.1f}%) / {len(df_imported)-pos:.0f} negativos")


def main():
    ap = argparse.ArgumentParser(description="Exportar datos de Convex a CSV para DataMining 2")
    ap.add_argument("--url", type=str, default=None,
                    help="URL del sitio Convex (ej: https://xxx.convex.site)")
    ap.add_argument("--api-key", type=str, default=None,
                    help="API key de Convex (opcional)")
    ap.add_argument("--limit", type=int, default=10000,
                    help="Maximo de registros a fetch (default: 10000)")
    ap.add_argument("--csv", type=str, default=None,
                    help="Archivo CSV existente para convertir/filtrar")
    ap.add_argument("--output", type=str, default=None,
                    help="Archivo CSV de salida")
    ap.add_argument("--no-filter", action="store_true",
                    help="No filtrar por martes 7h")
    ap.add_argument("--no-target", action="store_true",
                    help="No incluir columna should_irrigate")
    args = ap.parse_args()

    output = Path(args.output) if args.output else DATASETS / "convex_tuesday_7h.csv"

    # Modo 1: Leer CSV existente
    if args.csv:
        print(f"[mode] leyendo CSV existente: {args.csv}")
        import pandas as pd
        df = pd.read_csv(args.csv)
        rows = df.to_dict(orient="records")

    # Modo 2: Fetch desde Convex
    elif args.url:
        rows = fetch_via_http(args.url, args.api_key, args.limit)
        if not rows:
            print("[fallback] intentando via npx...")
            rows = fetch_via_npx(args.url, args.limit)
    else:
        print("[error] especifica --url o --csv")
        ap.print_help()
        sys.exit(1)

    if not rows:
        print("[done] sin datos")
        sys.exit(0)

    # Filtrar martes 7h
    if not args.no_filter:
        rows = filter_tuesday_7h(rows)

    # Guardar
    normalize_and_save(rows, output, add_target=not args.no_target)

    print(f"\n[done] dataset listo para DataMining 2: {output}")
    print(f"       Ejecuta: python data_mining_2.py --source convex")


if __name__ == "__main__":
    main()
