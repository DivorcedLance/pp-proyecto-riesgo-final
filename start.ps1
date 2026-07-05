# =============================================================================
#  start.ps1 -- Arranca el sistema completo desde la raiz
# =============================================================================
#  Uso:  .\start.ps1
#
#  Pasos:
#    1. Verifica / crea el .venv
#    2. Instala dependencias de backend/requirements.txt
#    3. Crea backend/.env si no existe
#    4. Genera TARP.csv sintetico si no existe
#    5. Arranca el Flask en http://localhost:5000/
#    6. (Opcional) Arranca el Dashboard Streamlit en :8501
# =============================================================================

param(
    [switch]$NoStreamlit = $false
)

$ErrorActionPreference = "Stop"
$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$VenvDir   = Join-Path $ScriptDir ".venv"
$VenvPy    = Join-Path $VenvDir "Scripts\python.exe"
$ReqFile   = Join-Path $ScriptDir "backend\requirements.txt"
$EnvFile   = Join-Path $ScriptDir "backend\.env"
$EnvEx     = Join-Path $ScriptDir "backend\.env.example"
$TarpCsv   = Join-Path $ScriptDir "data_mining\dataset\TARP.csv"
$AppPy     = Join-Path $ScriptDir "backend\app.py"
$StreamlitPy = Join-Path $ScriptDir "backend\dashboard_streamlit.py"
$GenTarp   = Join-Path $ScriptDir "data_mining\dataset\generar_tarp_sintetico.py"

# ── 1. venv ──────────────────────────────────────────────────────────────────
if (-not (Test-Path -LiteralPath $VenvPy)) {
    Write-Host "[1/5] Creando .venv..." -ForegroundColor Cyan
    $SysPy = "C:\Users\divor\AppData\Local\Programs\Python\Python313\python.exe"
    if (-not (Test-Path -LiteralPath $SysPy)) {
        $SysPy = (Get-Command python -ErrorAction SilentlyContinue).Source
    }
    & $SysPy -m venv $VenvDir
} else {
    Write-Host "[1/5] .venv ya existe" -ForegroundColor DarkGray
}

# ── 2. Dependencias ──────────────────────────────────────────────────────────
Write-Host "[2/5] Instalando dependencias..." -ForegroundColor Cyan
& $VenvPy -m pip install -q -r $ReqFile
Write-Host "      OK flask, flask-cors, scikit-learn, streamlit, ..." -ForegroundColor DarkGray

# ── 3. .env ──────────────────────────────────────────────────────────────────
if (-not (Test-Path -LiteralPath $EnvFile)) {
    Write-Host "[3/5] Creando backend\.env desde plantilla..." -ForegroundColor Cyan
    Copy-Item -LiteralPath $EnvEx -Destination $EnvFile
} else {
    Write-Host "[3/5] backend\.env ya existe" -ForegroundColor DarkGray
}

# ── 4. TARP sintetico ─────────────────────────────────────────────────────────
if (-not (Test-Path -LiteralPath $TarpCsv)) {
    Write-Host "[4/5] Generando TARP sintetico (100k muestras, ~5 s)..." -ForegroundColor Cyan
    & $VenvPy $GenTarp
} else {
    Write-Host "[4/5] TARP.csv ya existe" -ForegroundColor DarkGray
}

# ── 5. Arrancar Flask ────────────────────────────────────────────────────────
Write-Host ""
Write-Host "[5/5] Arrancando Flask en http://localhost:5000/ ..." -ForegroundColor Green
Write-Host "      Dashboard HTML  : http://localhost:5000/" -ForegroundColor Cyan
Write-Host "      Health           : http://localhost:5000/health" -ForegroundColor Cyan
Write-Host "      Presiona Ctrl+C en esta terminal para detener." -ForegroundColor DarkGray
Write-Host ""

if (-not $NoStreamlit -and (Test-Path -LiteralPath $StreamlitPy)) {
    Write-Host "Para arrancar el dashboard Streamlit (academico, separado):" -ForegroundColor DarkGray
    Write-Host "  .\streamlit.ps1" -ForegroundColor Yellow
    Write-Host ""
}

# Inicia Flask en foreground (Ctrl+C para detener)
& $VenvPy $AppPy
