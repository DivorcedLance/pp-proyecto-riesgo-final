# =============================================================================
#  streamlit.ps1 -- Arranca SOLO el dashboard Streamlit (panel academico)
# =============================================================================
#  Asume que el Flask ya esta corriendo en :5000.
#  Levanta Streamlit en http://localhost:8501
# =============================================================================

$ErrorActionPreference = "Stop"
$ScriptDir  = Split-Path -Parent $MyInvocation.MyCommand.Path
$VenvPy     = Join-Path $ScriptDir ".venv\Scripts\python.exe"
$Streamlit  = Join-Path $ScriptDir ".venv\Scripts\streamlit.exe"
$DashPy     = Join-Path $ScriptDir "backend\dashboard_streamlit.py"
$EnvFile    = Join-Path $ScriptDir "backend\.env"

if (-not (Test-Path -LiteralPath $Streamlit)) {
    Write-Host "ERROR: streamlit.exe no esta en el venv." -ForegroundColor Red
    Write-Host "       Correr primero:  .\start.ps1" -ForegroundColor Yellow
    exit 1
}

# Cargar el .env en el proceso actual para que Streamlit herede las variables.
# Esto es necesario porque dashboard_streamlit.py hace os.getenv("FIREBASE_URL")
# y sin esto, FIREBASE_URL queda vacia y el historial aparece vacio.
if (Test-Path -LiteralPath $EnvFile) {
    Get-Content -LiteralPath $EnvFile | ForEach-Object {
        $line = $_.Trim()
        if ($line -and -not $line.StartsWith("#") -and $line -match '^([^=]+)=(.*)$') {
            $name  = $matches[1].Trim()
            $value = $matches[2].Trim()
            # Solo exporta las vars que el dashboard Streamlit necesita
            if ($name -in @("FIREBASE_URL", "API_BASE_URL", "TELEGRAM_BOT_TOKEN", "TELEGRAM_CHAT_ID")) {
                [System.Environment]::SetEnvironmentVariable($name, $value, "Process")
                Write-Host "[env] $name = $value" -ForegroundColor DarkGray
            }
        }
    }
} else {
    Write-Host "WARN: $EnvFile no existe -- FIREBASE_URL estara vacia" -ForegroundColor Yellow
}

Write-Host ""
Write-Host "Arrancando Streamlit en http://localhost:8501 ..." -ForegroundColor Green
Write-Host "Lee /api/iot/status de Flask + Firebase directo." -ForegroundColor DarkGray
Write-Host "Presiona Ctrl+C para detener." -ForegroundColor DarkGray
Write-Host ""

& $Streamlit run $DashPy
