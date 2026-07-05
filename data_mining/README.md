# data_mining/  --  Pipeline de entrenamiento y comparativa

Esta carpeta contiene todo lo necesario para reproducir el entrenamiento
del modelo Edge AI y la comparativa de la Tabla 2 del documento.

## Contenido

| Archivo | Que hace |
|---|---|
| `proyecto_ml_completo.py` | Entrena el Decision Tree (max_depth=8) sobre TARP y exporta `modelo_edge.h` (codigo C puro, 147 nodos). |
| `modelo_edge.h`           | Copia del modelo entrenado (la misma que usa `backend/` y `esp32/`). |
| `dataset/generar_tarp_sintetico.py` | Genera `TARP.csv` (100,000 muestras sinteticas) si no existe. |
| `modelos/comparativa_modelos.py`   | Entrena las 6 configuraciones del MD (DT, RF, GB) y muestra la Tabla 2. |

## Flujo de uso

```powershell
# 1) Generar el dataset (solo la primera vez, ~5 s)
.\.venv\Scripts\python.exe dataset\generar_tarp_sintetico.py

# 2) Reentrenar el modelo de produccion
.\.venv\Scripts\python.exe proyecto_ml_completo.py
#  -> imprime accuracy, F1, matriz de confusion
#  -> regenera modelo_edge.h (copiar a backend/ y esp32/ si se quiere actualizar)

# 3) Reproducir la comparativa de la Tabla 2
.\.venv\Scripts\python.exe modelos\comparativa_modelos.py
#  -> tarda ~3 min con 100k muestras
```

## Donde se usa el modelo

- `backend/modelo_edge.h` -- se carga en `app.py` para los tests
- `esp32/sketch.ino`     -- se compila dentro del firmware del ESP32

Cada vez que reentrenas, copia el nuevo `modelo_edge.h` a las dos carpetas
anteriores:

```powershell
Copy-Item modelo_edge.h ..\backend\modelo_edge.h -Force
Copy-Item modelo_edge.h ..\esp32\modelo_edge.h -Force
# (esp32/modelo_edge.h se copia automaticamente desde backend/modelo_edge.h
#  en cada build.ps1, asi que normalmente no hace falta manual)
```

## Donde queda el dataset

- `data_mining/dataset/TARP.csv` (100,000 filas, ~13 MB)

Esta excluido del repo (ver `.gitignore`) porque se regenera. Si queres
usar el dataset real, ponelo en `data_mining/dataset/TARP.csv` y el script
lo detecta automaticamente (variable de entorno `TARP_CSV`).
