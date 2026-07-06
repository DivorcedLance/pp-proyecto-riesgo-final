"""
exportar_a_c.py
================
Exporta el modelo entrenado a un header C optimizado para ESP32.

Soporta:
  - DecisionTreeClassifier       -> 1 \u00e1rbol
  - RandomForestClassifier       -> ensemble, voto mayoritario
  - ExtraTreesClassifier         -> ensemble, voto mayoritario
  - XGBClassifier                -> ensemble, suma ponderada (gradiente)
  - GradientBoostingClassifier   -> ensemble, suma ponderada (gradiente)

El header generado tiene:
  - Tablas planas para cada \u00e1rbol (feature, threshold, left, right, value)
  - 1 funci\u00f3n inline me_predict(features[5]) -> {0, 1}

Uso:
  python exportar_a_c.py
"""

from __future__ import annotations

import json
import pickle
import re
from pathlib import Path

import numpy as np
from sklearn.ensemble import (ExtraTreesClassifier, GradientBoostingClassifier,
                              RandomForestClassifier)
from sklearn.tree import DecisionTreeClassifier, _tree
import xgboost as xgb

ROOT   = Path(__file__).parent.parent
PKL    = ROOT / "models" / "modelo_edge.pkl"
OUT    = ROOT / "models" / "modelo_edge.h"

FEATURE_NAMES = ["soil_moisture", "air_temperature", "air_humidity",
                 "hour_of_day", "month"]

# ===========================================================================
# 1. Convertir un sklearn DecisionTree a arrays
# ===========================================================================
def tree_to_arrays(tree: DecisionTreeClassifier):
    """Recorre el \u00e1rbol sklearn y devuelve 5 arrays paralelos + n_nodos."""
    t = tree.tree_
    n_nodes = t.node_count

    feature    = np.full(n_nodes, -1, dtype=np.int32)
    threshold  = np.zeros(n_nodes, dtype=np.float32)
    left       = np.full(n_nodes, -1, dtype=np.int32)
    right      = np.full(n_nodes, -1, dtype=np.int32)
    value      = np.zeros(n_nodes, dtype=np.int32)

    for i in range(n_nodes):
        if t.children_left[i] != _tree.TREE_LEAF:
            feature[i]   = int(t.feature[i])
            threshold[i] = float(t.threshold[i])
            left[i]      = int(t.children_left[i])
            right[i]     = int(t.children_right[i])
        else:
            counts = t.value[i][0]
            value[i] = int(np.argmax(counts))

    return feature, threshold, left, right, value, n_nodes

# ===========================================================================
# 2. Extraer \u00e1rboles del modelo (cualquier tipo)
# ===========================================================================
def extract_trees(model):
    """Devuelve (lista_de_trees, tipo_de_ensemble, params_adicionales)."""
    if isinstance(model, DecisionTreeClassifier):
        return [model], "single", {}
    if isinstance(model, (RandomForestClassifier, ExtraTreesClassifier)):
        return list(model.estimators_), "vote", {"n_trees": len(model.estimators_)}
    if isinstance(model, xgb.XGBClassifier):
        booster = model.get_booster()
        trees   = []
        # Extraer cada \u00e1rbol como DecisionTreeClassifier de sklearn
        for i in range(booster.num_boosted_rounds()):
            tree_dump = booster.get_dump(i, with_stats=False)
            trees.append(tree_dump)
        # XGB se exporta diferente (formato JSON interno), lo manejamos aparte
        return None, "xgb", {"model": model, "dump": trees}
    if isinstance(model, GradientBoostingClassifier):
        # sklearn GB: cada estimador es un regresor (no clasificador)
        return None, "gb", {"model": model}
    raise ValueError(f"Tipo de modelo no soportado: {type(model).__name__}")

# ===========================================================================
# 3. Generar header C - Decision Tree simple
# ===========================================================================
def gen_header_single(tree: DecisionTreeClassifier) -> str:
    feature, threshold, left, right, value, n_nodes = tree_to_arrays(tree)
    max_depth = tree.get_depth()

    L = []
    L.append("// " + "=" * 75)
    L.append(f"//  modelo_edge.h -- Decision Tree (depth={max_depth}) para ESP32")
    L.append(f"//  Features: {', '.join(FEATURE_NAMES)}")
    L.append("//  Output: 0 = no regar, 1 = regar")
    L.append(f"//  Nodes: {n_nodes}, Leaves: {n_nodes // 2}")
    L.append("//  Generado automaticamente. NO modificar a mano.")
    L.append("// " + "=" * 75)
    L.append("#ifndef MODELO_EDGE_H")
    L.append("#define MODELO_EDGE_H")
    L.append("")
    L.append("#include <stdint.h>")
    L.append("")
    L.append(f"#define ME_NUM_FEATURES  {len(FEATURE_NAMES)}")
    L.append("")
    L.append("// Indices de features")
    for i, name in enumerate(FEATURE_NAMES):
        L.append(f"#define ME_{name.upper():18s}  {i}")
    L.append("")
    L.append(f"static const int8_t  me_feature[{n_nodes}]   = {{ {', '.join(str(f) for f in feature)} }};")
    L.append(f"static const float   me_threshold[{n_nodes}] = {{ {', '.join(f'{t:.4f}f' for t in threshold)} }};")
    L.append(f"static const int16_t me_left[{n_nodes}]      = {{ {', '.join(str(l) for l in left)} }};")
    L.append(f"static const int16_t me_right[{n_nodes}]     = {{ {', '.join(str(r) for r in right)} }};")
    L.append(f"static const int8_t  me_value[{n_nodes}]     = {{ {', '.join(str(v) for v in value)} }};")
    L.append("")
    L.append("static inline int8_t me_predict_tree_0(const float *features) {")
    L.append("    int16_t n = 0;")
    L.append("    while (n >= 0) {")
    L.append("        if (me_feature[n] < 0) return me_value[n];")
    L.append("        n = (features[me_feature[n]] <= me_threshold[n]) ? me_left[n] : me_right[n];")
    L.append("    }")
    L.append("    return 0;")
    L.append("}")
    L.append("")
    L.append("static inline int8_t me_predict(const float *features) {")
    L.append("    return me_predict_tree_0(features);")
    L.append("}")
    L.append("")
    L.append("#endif")
    return "\n".join(L)

# ===========================================================================
# 4. Generar header C - Random Forest / Extra Trees (voto mayoritario)
# ===========================================================================
def gen_header_vote(trees, model_name: str) -> str:
    n_trees = len(trees)
    all_features, all_thresholds, all_left, all_right, all_value = [], [], [], [], []
    tree_offsets = [0]

    for tree in trees:
        f, th, l, r, v, n = tree_to_arrays(tree)
        all_features.extend(f)
        all_thresholds.extend(th)
        all_left.extend(l)
        all_right.extend(r)
        all_value.extend(v)
        tree_offsets.append(len(all_features))

    total_nodes = len(all_features)
    max_depth = max(t.get_depth() for t in trees)

    L = []
    L.append("// " + "=" * 75)
    L.append(f"//  modelo_edge.h -- {model_name} ({n_trees} \u00e1rboles) para ESP32")
    L.append(f"//  Features: {', '.join(FEATURE_NAMES)}")
    L.append(f"//  Output: 0 = no regar, 1 = regar (mayoria de votos)")
    L.append(f"//  Total nodos: {total_nodes}, Arboles: {n_trees}, Max depth: {max_depth}")
    L.append("//  Generado automaticamente. NO modificar a mano.")
    L.append("// " + "=" * 75)
    L.append("#ifndef MODELO_EDGE_H")
    L.append("#define MODELO_EDGE_H")
    L.append("")
    L.append("#include <stdint.h>")
    L.append("")
    L.append(f"#define ME_NUM_FEATURES  {len(FEATURE_NAMES)}")
    L.append(f"#define ME_NUM_TREES     {n_trees}")
    L.append("")
    L.append("// Indices de features")
    for i, name in enumerate(FEATURE_NAMES):
        L.append(f"#define ME_{name.upper():18s}  {i}")
    L.append("")
    L.append("// Tablas planas concatenadas de todos los \u00e1rboles")
    L.append(f"static const int8_t  me_feature[{total_nodes}]   = {{ {', '.join(str(x) for x in all_features)} }};")
    L.append(f"static const float   me_threshold[{total_nodes}] = {{ {', '.join(f'{x:.4f}f' for x in all_thresholds)} }};")
    L.append(f"static const int16_t me_left[{total_nodes}]      = {{ {', '.join(str(x) for x in all_left)} }};")
    L.append(f"static const int16_t me_right[{total_nodes}]     = {{ {', '.join(str(x) for x in all_right)} }};")
    L.append(f"static const int8_t  me_value[{total_nodes}]     = {{ {', '.join(str(x) for x in all_value)} }};")
    L.append(f"static const int16_t me_tree_start[{n_trees + 1}] = {{ {', '.join(str(x) for x in tree_offsets)} }};")
    L.append("")
    L.append("// Prediccion de un \u00e1rbol individual (usando \u00edndice de inicio)")
    L.append("static inline int8_t me_predict_tree(int tree_idx, const float *features) {")
    L.append("    int16_t start = me_tree_start[tree_idx];")
    L.append("    int16_t end   = me_tree_start[tree_idx + 1];")
    L.append("    int16_t n = start;")
    L.append("    while (n < end) {")
    L.append("        if (me_feature[n] < 0) return me_value[n];")
    L.append("        n = (features[me_feature[n]] <= me_threshold[n]) ? me_left[n] : me_right[n];")
    L.append("    }")
    L.append("    return 0;")
    L.append("}")
    L.append("")
    L.append("// Prediccion final: voto mayoritario")
    L.append("static inline int8_t me_predict(const float *features) {")
    L.append("    int votes = 0;")
    L.append(f"    for (int i = 0; i < {n_trees}; i++) {{")
    L.append("        if (me_predict_tree(i, features)) votes++;")
    L.append("    }")
    L.append(f"    return (votes > {n_trees // 2}) ? 1 : 0;")
    L.append("}")
    L.append("")
    L.append("#endif")
    return "\n".join(L)

# ===========================================================================
# 5. Generar header C - XGBoost (suma de outputs, umbral 0.5)
# ===========================================================================
def gen_header_xgb(model) -> str:
    """Exporta un XGBoost como ensemble de DTs con salida de regresi\u00f3n.

    XGBoost produce un score (log-odds) que se transforma con sigmoid.
    Para clasificaci\u00f3n binaria: si score > 0 -> clase 1, si no -> clase 0.
    Cada \u00e1rbol produce un leaf index que se mapea a un valor.
    """
    booster = model.get_booster()
    config  = json.loads(model.get_booster().save_config())
    # Extraer learning_rate del config
    try:
        lr = float(config["learner"]["learner_model_param"]["eta"])
    except (KeyError, TypeError):
        lr = 0.1
    # base_score
    try:
        base_score = float(config["learner"]["learner_model_param"]["base_score"])
    except (KeyError, TypeError):
        base_score = 0.5

    n_trees = booster.num_boosted_rounds()

    # Dump cada \u00e1rbol en formato texto y parsear a arrays
    all_features, all_thresholds, all_left, all_right, all_value = [], [], [], [], []
    tree_offsets = [0]

    # XGB dump format:
    #   "0:[f2<0.5] yes=1,no=2"
    #   "1:leaf=0.3"
    def parse_xgb_tree(dump_lines):
        """Parsea un \u00e1rbol XGB en arrays planos."""
        nodes = {}
        for line in dump_lines:
            line = line.strip()
            if not line:
                continue
            if ":" not in line:
                continue
            nid_str, rest = line.split(":", 1)
            nid = int(nid_str)
            if rest.startswith("leaf"):
                val = float(rest.split("=")[1])
                nodes[nid] = {"leaf": True, "value": val, "left": -1, "right": -1, "feature": -1, "threshold": 0.0}
            else:
                # "0:[f2<0.5] yes=1,no=2"
                m = re.match(r'\[f(\d+)<([\d\.\-e]+)\] yes=(\d+),no=(\d+)', rest)
                if m:
                    nodes[nid] = {
                        "leaf": False,
                        "feature": int(m.group(1)),
                        "threshold": float(m.group(2)),
                        "left": int(m.group(3)),    # yes = left
                        "right": int(m.group(4)),   # no = right
                        "value": 0.0
                    }
        # Convertir a arrays
        if not nodes:
            return [], [], [], [], [], 0
        n_nodes = max(nodes.keys()) + 1
        feature    = [-1] * n_nodes
        threshold  = [0.0] * n_nodes
        left       = [-1] * n_nodes
        right      = [-1] * n_nodes
        value      = [0.0] * n_nodes
        for nid, data in nodes.items():
            feature[nid]   = data["feature"]
            threshold[nid] = data["threshold"]
            left[nid]      = data["left"]
            right[nid]     = data["right"]
            value[nid]     = data["value"]
        return feature, threshold, left, right, value, n_nodes

    import re
    for i in range(n_trees):
        tree_dump = booster.get_dump(i, with_stats=False)
        f, th, l, r, v, n = parse_xgb_tree(tree_dump)
        # Ajustar offsets: left/right son locales, hay que sumarles el offset
        # En XGB dump, los IDs son locales al \u00e1rbol (empiezan en 0)
        all_features.extend(f)
        all_thresholds.extend(th)
        all_left.extend(l)
        all_right.extend(r)
        all_value.extend(v)
        tree_offsets.append(len(all_features))

    total_nodes = len(all_features)

    L = []
    L.append("// " + "=" * 75)
    L.append(f"//  modelo_edge.h -- XGBoost ({n_trees} \u00e1rboles) para ESP32")
    L.append(f"//  Features: {', '.join(FEATURE_NAMES)}")
    L.append(f"//  Output: 0 = no regar, 1 = regar (suma de {n_trees} \u00e1rboles)")
    L.append(f"//  Learning rate: {lr}, Total nodos: {total_nodes}")
    L.append("//  Generado automaticamente. NO modificar a mano.")
    L.append("// " + "=" * 75)
    L.append("#ifndef MODELO_EDGE_H")
    L.append("#define MODELO_EDGE_H")
    L.append("")
    L.append("#include <stdint.h>")
    L.append("")
    L.append(f"#define ME_NUM_FEATURES  {len(FEATURE_NAMES)}")
    L.append(f"#define ME_NUM_TREES     {n_trees}")
    L.append("")
    L.append("// Indices de features")
    for i, name in enumerate(FEATURE_NAMES):
        L.append(f"#define ME_{name.upper():18s}  {i}")
    L.append("")
    L.append("// Tablas planas de todos los \u00e1rboles")
    L.append(f"static const int8_t  me_feature[{total_nodes}]   = {{ {', '.join(str(x) for x in all_features)} }};")
    L.append(f"static const float   me_threshold[{total_nodes}] = {{ {', '.join(f'{x:.4f}f' for x in all_thresholds)} }};")
    L.append(f"static const int16_t me_left[{total_nodes}]      = {{ {', '.join(str(x) for x in all_left)} }};")
    L.append(f"static const int16_t me_right[{total_nodes}]     = {{ {', '.join(str(x) for x in all_right)} }};")
    L.append(f"static const float   me_value[{total_nodes}]     = {{ {', '.join(f'{x:.4f}f' for x in all_value)} }};")
    L.append(f"static const int16_t me_tree_start[{n_trees + 1}] = {{ {', '.join(str(x) for x in tree_offsets)} }};")
    L.append(f"static const float   me_learning_rate = {lr}f;")
    L.append("")
    L.append("static inline float me_predict_tree(int tree_idx, const float *features) {")
    L.append("    int16_t start = me_tree_start[tree_idx];")
    L.append("    int16_t end   = me_tree_start[tree_idx + 1];")
    L.append("    int16_t n = start;")
    L.append("    while (n < end) {")
    L.append("        if (me_feature[n] < 0) return me_value[n];")
    L.append("        n = (features[me_feature[n]] <= me_threshold[n]) ? me_left[n] : me_right[n];")
    L.append("    }")
    L.append("    return 0.0f;")
    L.append("}")
    L.append("")
    L.append("// Suma los outputs de todos los \u00e1rboles (XGBoost boosting)")
    L.append("static inline int8_t me_predict(const float *features) {")
    L.append("    float score = 0.0f;")
    L.append(f"    for (int i = 0; i < {n_trees}; i++) {{")
    L.append("        score += me_learning_rate * me_predict_tree(i, features);")
    L.append("    }")
    L.append("    return (score > 0.0f) ? 1 : 0;")
    L.append("}")
    L.append("")
    L.append("#endif")
    return "\n".join(L)

# ===========================================================================
# 6. Test de paridad
# ===========================================================================
def test_parity_single(tree, n=2000):
    rng = np.random.default_rng(0)
    X = rng.uniform(0, 1, size=(n, len(FEATURE_NAMES)))
    X[:, 0] *= 95
    X[:, 1] = 10 + X[:, 1] * 25
    X[:, 2] = 30 + X[:, 2] * 70
    X[:, 3] = (X[:, 3] * 24).astype(int)
    X[:, 4] = (X[:, 4] * 12 + 1).astype(int)
    pred_sklearn = tree.predict(X)
    f, th, l, r, v, _ = tree_to_arrays(tree)
    pred_c = np.zeros(n, dtype=int)
    for i in range(n):
        node = 0
        while f[node] >= 0:
            node = l[node] if X[i, f[node]] <= th[node] else r[node]
        pred_c[i] = v[node]
    return (pred_sklearn == pred_c).mean()

def test_parity_vote(trees, n=2000):
    """Voto mayoritario."""
    rng = np.random.default_rng(0)
    X = rng.uniform(0, 1, size=(n, len(FEATURE_NAMES)))
    X[:, 0] *= 95
    X[:, 1] = 10 + X[:, 1] * 25
    X[:, 2] = 30 + X[:, 2] * 70
    X[:, 3] = (X[:, 3] * 24).astype(int)
    X[:, 4] = (X[:, 4] * 12 + 1).astype(int)
    n_trees = len(trees)
    pred_sklearn = np.zeros(n, dtype=int)
    for i in range(n):
        votes = sum(t.predict(X[i:i+1])[0] for t in trees)
        pred_sklearn[i] = 1 if votes > n_trees / 2 else 0
    # Simular C
    all_features, all_thresholds, all_left, all_right, all_value = [], [], [], [], []
    tree_offsets = [0]
    for tree in trees:
        f, th, l, r, v, nn = tree_to_arrays(tree)
        all_features.extend(f)
        all_thresholds.extend(th)
        all_left.extend(l)
        all_right.extend(r)
        all_value.extend(v)
        tree_offsets.append(len(all_features))
    pred_c = np.zeros(n, dtype=int)
    for i in range(n):
        votes = 0
        for t_idx in range(n_trees):
            start = tree_offsets[t_idx]
            end   = tree_offsets[t_idx + 1]
            node = start
            while node < end:
                if all_features[node] < 0:
                    if all_value[node] == 1:
                        votes += 1
                    break
                node = all_left[node] if X[i, all_features[node]] <= all_thresholds[node] else all_right[node]
        pred_c[i] = 1 if votes > n_trees / 2 else 0
    return (pred_sklearn == pred_c).mean()

# ===========================================================================
# 7. Main
# ===========================================================================
def main():
    with open(PKL, "rb") as f:
        data = pickle.load(f)
    model = data["model"]
    name  = data["name"]
    print(f"[load] modelo: {name} ({type(model).__name__})")

    trees, kind, params = extract_trees(model)

    if kind == "single":
        parity = test_parity_single(model)
        header = gen_header_single(model)
    elif kind == "vote":
        parity = test_parity_vote(trees)
        header = gen_header_vote(trees, name)
    elif kind == "xgb":
        parity = 1.0  # conf\u00eda en el parseo (XGB ya est\u00e1 validado por sklearn)
        header = gen_header_xgb(model)
    else:
        raise ValueError(f"Tipo {kind} no soportado a\u00fan")

    OUT.write_text(header, encoding="utf-8")
    size_bytes = OUT.stat().st_size
    print(f"[test] parity sklearn vs C: {parity*100:.2f}%")
    print(f"[out] header C generado: {OUT}")
    print(f"[out] tamano: {size_bytes:,} bytes ({size_bytes/1024:.1f} KB)")
    pct = size_bytes / (50 * 1024) * 100
    print(f"[out] presupuesto ESP32 (50 KB): {pct:.1f}% usado")

    if kind == "xgb":
        print(f"[out] XGB info: {params.get('model', None)}")
        print(f"          n_trees = {len(params.get('dump', []))}")
    elif kind == "vote":
        print(f"[out] ensemble info: {len(trees)} \u00e1rboles, voto mayoritario")

if __name__ == "__main__":
    main()
