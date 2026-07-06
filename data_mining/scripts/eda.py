"""
eda.py
======
Análisis Exploratorio de Datos (EDA) del dataset de parque-riego.
Genera gráficos en data_mining/reports/.

Uso:
  python eda.py
"""

from pathlib import Path

import matplotlib
matplotlib.use("Agg")  # sin GUI

import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
import seaborn as sns

ROOT  = Path(__file__).parent.parent
CSV   = ROOT / "datasets" / "processed" / "parque_riego.csv"
REPORTS = ROOT / "reports"
REPORTS.mkdir(parents=True, exist_ok=True)

df = pd.read_csv(CSV)

FEATURES = ["soil_moisture", "air_temperature", "air_humidity", "hour_of_day", "month", "rainfall_24h"]
TARGET   = "should_irrigate"

# Estilo
sns.set_theme(style="whitegrid", palette="muted", font_scale=1.0)
plt.rcParams["figure.figsize"] = (10, 5)
plt.rcParams["savefig.dpi"] = 120
plt.rcParams["savefig.bbox"] = "tight"

# ---------------------------------------------------------------------------
# 1. Distribución del target
# ---------------------------------------------------------------------------
fig, ax = plt.subplots(1, 2, figsize=(10, 4))

counts = df[TARGET].value_counts().sort_index()
colors = ["#ef4444", "#10b981"]
ax[0].bar(["No regar (0)", "Regar (1)"], counts.values, color=colors)
ax[0].set_title("Distribución del target", fontweight="bold")
ax[0].set_ylabel("Cantidad de muestras")
for i, v in enumerate(counts.values):
    ax[0].text(i, v + 1500, f"{v:,}\n({v/len(df)*100:.1f}%)", ha="center", fontweight="bold")

ax[1].pie(counts.values, labels=["No regar", "Regar"], colors=colors, autopct="%1.1f%%",
          startangle=90, wedgeprops={"edgecolor": "white", "linewidth": 2})
ax[1].set_title("Proporción del target", fontweight="bold")

plt.suptitle("EDA 1/6 - Target", fontsize=13, fontweight="bold")
plt.savefig(REPORTS / "01_target_distribucion.png")
plt.close()

# ---------------------------------------------------------------------------
# 2. Histogramas de features
# ---------------------------------------------------------------------------
fig, axes = plt.subplots(2, 3, figsize=(14, 8))
axes = axes.flatten()

for i, f in enumerate(FEATURES):
    ax = axes[i]
    df[f].hist(ax=ax, bins=40, color="#3b82f6", edgecolor="white", alpha=0.85)
    ax.set_title(f, fontweight="bold")
    ax.set_ylabel("Frecuencia")
    ax.grid(alpha=0.3)

plt.suptitle("EDA 2/6 - Distribución de features", fontsize=13, fontweight="bold")
plt.savefig(REPORTS / "02_features_distribucion.png")
plt.close()

# ---------------------------------------------------------------------------
# 3. Heatmap de correlaciones
# ---------------------------------------------------------------------------
fig, ax = plt.subplots(figsize=(8, 6))
corr = df[FEATURES + [TARGET]].corr()
mask = np.triu(np.ones_like(corr, dtype=bool), k=1)
sns.heatmap(corr, mask=mask, annot=True, fmt=".2f", cmap="RdBu_r", center=0,
            square=True, linewidths=1, ax=ax, cbar_kws={"shrink": 0.8})
ax.set_title("EDA 3/6 - Correlación entre variables", fontsize=13, fontweight="bold")
plt.savefig(REPORTS / "03_correlaciones.png")
plt.close()

# ---------------------------------------------------------------------------
# 4. Tasa de riego por humedad del suelo
# ---------------------------------------------------------------------------
fig, axes = plt.subplots(1, 3, figsize=(16, 5))

df["sm_bin"] = pd.cut(df["soil_moisture"], bins=[0, 20, 30, 40, 50, 60, 70, 80, 100])
sm_rate = df.groupby("sm_bin", observed=True)[TARGET].mean()
axes[0].bar(range(len(sm_rate)), sm_rate.values, color="#10b981", edgecolor="white")
axes[0].set_xticks(range(len(sm_rate)))
axes[0].set_xticklabels([f"{int(b.left)}-{int(b.right)}" for b in sm_rate.index], rotation=45)
axes[0].set_xlabel("Humedad del suelo (%)")
axes[0].set_ylabel("Tasa de 'regar'")
axes[0].set_title("Por humedad del suelo", fontweight="bold")
axes[0].set_ylim(0, 1)

month_rate = df.groupby("month")[TARGET].mean()
axes[1].bar(month_rate.index, month_rate.values, color="#3b82f6", edgecolor="white")
axes[1].set_xticks(range(1, 13))
axes[1].set_xlabel("Mes")
axes[1].set_ylabel("Tasa de 'regar'")
axes[1].set_title("Por mes", fontweight="bold")
axes[1].set_ylim(0, 1)

hour_rate = df.groupby("hour_of_day")[TARGET].mean()
axes[2].bar(hour_rate.index, hour_rate.values, color="#f59e0b", edgecolor="white")
axes[2].set_xticks(range(0, 24, 2))
axes[2].set_xlabel("Hora del día")
axes[2].set_ylabel("Tasa de 'regar'")
axes[2].set_title("Por hora del día", fontweight="bold")
axes[2].set_ylim(0, 1)

plt.suptitle("EDA 4/6 - Tasa de 'regar' por variable", fontsize=13, fontweight="bold")
plt.savefig(REPORTS / "04_tasa_regar.png")
plt.close()

# ---------------------------------------------------------------------------
# 5. Boxplots: features vs target
# ---------------------------------------------------------------------------
fig, axes = plt.subplots(2, 3, figsize=(14, 8))
axes = axes.flatten()

for i, f in enumerate(FEATURES):
    ax = axes[i]
    sns.boxplot(data=df, x=TARGET, y=f, ax=ax, palette=["#ef4444", "#10b981"], hue=TARGET, legend=False)
    ax.set_title(f, fontweight="bold")
    ax.set_xticklabels(["No regar", "Regar"])
    ax.set_xlabel("")
    ax.grid(alpha=0.3)

plt.suptitle("EDA 5/6 - Distribución de features según target", fontsize=13, fontweight="bold")
plt.savefig(REPORTS / "05_features_vs_target.png")
plt.close()

# ---------------------------------------------------------------------------
# 6. Pairplot simplificado (3 features más relevantes)
# ---------------------------------------------------------------------------
key_features = ["soil_moisture", "air_temperature", "month", TARGET]
g = sns.pairplot(df[key_features].sample(2000, random_state=42), hue=TARGET,
                 palette=["#ef4444", "#10b981"], diag_kind="kde", plot_kws={"alpha": 0.6, "s": 20})
g.fig.suptitle("EDA 6/6 - Pairplot (3 features clave + target)", y=1.02, fontsize=13, fontweight="bold")
g.savefig(REPORTS / "06_pairplot.png")
plt.close()

print(f"[eda] 6 gr\u00e1ficos guardados en {REPORTS}/")
for png in sorted(REPORTS.glob("*.png")):
    print(f"   - {png.name}")
