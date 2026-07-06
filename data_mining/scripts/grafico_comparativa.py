"""
grafico_comparativa.py
======================
Genera el gr\u00e1fico comparativo de los modelos entrenados.

Uso:
  python grafico_comparativa.py
"""

from pathlib import Path

import matplotlib
matplotlib.use("Agg")

import matplotlib.pyplot as plt
import pandas as pd

ROOT    = Path(__file__).parent.parent
REPORTS = ROOT / "reports"
REPORTS.mkdir(parents=True, exist_ok=True)

df = pd.read_csv(REPORTS / "comparativa_modelos.csv").sort_values("accuracy", ascending=True)

# Seleccionar columnas clave
df_plot = df[["name", "accuracy", "precision", "recall", "f1", "size_kb", "train_time_s"]].copy()
df_plot.columns = ["Modelo", "Accuracy", "Precision", "Recall", "F1", "Size (KB)", "Train (s)"]

# ---------------------------------------------------------------------------
# 1. Barras horizontales: accuracy por modelo
# ---------------------------------------------------------------------------
fig, ax = plt.subplots(figsize=(12, 7))

colors = ["#ef4444" if "DT" not in n else "#10b981" for n in df["name"]]
df_sorted = df.sort_values("accuracy")

bars = ax.barh(df_sorted["name"], df_sorted["accuracy"], color=colors, edgecolor="white")
ax.set_xlim(0.78, 1.005)
ax.set_xlabel("Accuracy", fontweight="bold")
ax.set_title("Comparativa de modelos (ESP32-friendly)", fontsize=14, fontweight="bold")
ax.axvline(0.99, color="orange", linestyle="--", linewidth=1.5, label="Umbral 99%")
ax.grid(axis="x", alpha=0.3)
ax.legend(loc="lower right")

# Anotar size en cada barra
for i, (name, acc, size) in enumerate(zip(df_sorted["name"], df_sorted["accuracy"], df_sorted["size_kb"])):
    ax.text(acc + 0.001, i, f"{acc:.4f}  |  {size:.1f} KB", va="center", fontsize=8)

plt.tight_layout()
plt.savefig(REPORTS / "07_comparativa_modelos.png", dpi=120, bbox_inches="tight")
plt.close()
print(f"[out] guardado: {REPORTS / '07_comparativa_modelos.png'}")

# ---------------------------------------------------------------------------
# 2. Scatter: accuracy vs size (con F1 como color)
# ---------------------------------------------------------------------------
fig, ax = plt.subplots(figsize=(10, 7))

sc = ax.scatter(df["size_kb"], df["accuracy"], c=df["f1"], s=df["train_time_s"]*30 + 50,
                cmap="RdYlGn", edgecolors="black", linewidths=0.5, alpha=0.85)
cbar = plt.colorbar(sc, ax=ax, label="F1 score")
ax.set_xscale("log")
ax.set_xlabel("Tama\u00f1o del modelo (KB) - log scale", fontweight="bold")
ax.set_ylabel("Accuracy", fontweight="bold")
ax.set_title("Trade-off accuracy vs tama\u00f1o (color: F1, tama\u00f1o punto: train time)",
             fontsize=12, fontweight="bold")
ax.axhline(0.99, color="orange", linestyle="--", linewidth=1, alpha=0.5, label="99% acc")
ax.axvline(50, color="red", linestyle="--", linewidth=1, alpha=0.5, label="50 KB budget")
ax.grid(True, which="both", alpha=0.3)
ax.legend(loc="lower left")

# Anotar los mejores
for _, row in df.iterrows():
    if row["name"] in ("DT_depth6", "DT_depth8", "DT_depth10", "XGB_d4", "RF_n10"):
        ax.annotate(row["name"], (row["size_kb"], row["accuracy"]),
                    xytext=(5, 5), textcoords="offset points", fontsize=9, fontweight="bold")

plt.tight_layout()
plt.savefig(REPORTS / "08_tradeoff_accuracy_size.png", dpi=120, bbox_inches="tight")
plt.close()
print(f"[out] guardado: {REPORTS / '08_tradeoff_accuracy_size.png'}")

print("\n[done] gr\u00e1ficos de comparativa generados")
