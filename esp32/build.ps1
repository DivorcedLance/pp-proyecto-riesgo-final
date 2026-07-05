# =============================================================================
#  build.ps1 -- Compila el firmware del ESP32 (Wokwi / hardware fisico)
# =============================================================================
#  1. Lee la URL del tunnel desde `tunnel.txt` (1 sola linea).
#  2. La inyecta en `sketch.ino` reemplazando la linea `String API_BASE = "..."`.
#  3. Copia `modelo_edge.h` desde `../backend/modelo_edge.h`.
#  4. Compila con arduino-cli hacia esp32:esp32:esp32doit-devkit-v1.
#  5. Genera los artefactos (staging.ino.elf + staging.ino.bin) en ./build/ .
#
#  Requisitos:
#    - arduino-cli instalado y accesible en PATH
#    - Core esp32 instalado (`arduino-cli core install esp32:esp32`)
#    - Librerias Arduino: DHT sensor library, ArduinoJson, LiquidCrystal
#
#  Uso:
#    .\build.ps1
# =============================================================================

param(
    [string]$TunnelFile = "tunnel.txt"
)

$ErrorActionPreference = "Stop"
$ScriptDir   = Split-Path -Parent $MyInvocation.MyCommand.Path
$ProjectRoot = Split-Path -Parent $ScriptDir
$SketchSrc   = Join-Path $ScriptDir "sketch.ino"
$TunnelFile  = Join-Path $ScriptDir $TunnelFile
$BuildOutDir = Join-Path $ScriptDir "build"
$StagingDir  = Join-Path $ScriptDir "staging"
$ModelHdr    = Join-Path $ProjectRoot "backend\modelo_edge.h"

$Fqbn        = "esp32:esp32:esp32doit-devkit-v1"
$Board       = "ESP32 Dev Module"

function Write-Header([string]$msg) {
    Write-Host ""
    Write-Host "===============================================================" -ForegroundColor Cyan
    Write-Host "  $msg" -ForegroundColor Cyan
    Write-Host "===============================================================" -ForegroundColor Cyan
}

# -- 1. Lee la URL del tunnel --------------------------------------------------
$tunnelUrl = ""
if (Test-Path -LiteralPath $TunnelFile) {
    $tunnelUrl = (Get-Content -LiteralPath $TunnelFile -TotalCount 1).Trim()
} else {
    Write-Host "[build] WARN: $TunnelFile no existe. Creando uno vacio." -ForegroundColor Yellow
    Set-Content -LiteralPath $TunnelFile -Value ""
}

Write-Host "[build] URL del tunnel: $tunnelUrl"

# -- 2. Inyecta la URL en sketch.ino -------------------------------------------
function Update-SketchUrl {
    param([string]$NewUrl)
    $lines = Get-Content -LiteralPath $SketchSrc
    $found = $false
    for ($i = 0; $i -lt $lines.Count; $i++) {
        if ($lines[$i] -match '^\s*String\s+API_BASE\s*=\s*"[^"]*"\s*;') {
            $lines[$i] = "String API_BASE = `"$NewUrl`";"
            $found = $true
            break
        }
    }
    if ($found) {
        Set-Content -LiteralPath $SketchSrc -Value $lines
        Write-Host "[build] sketch.ino actualizado: API_BASE = $NewUrl" -ForegroundColor Cyan
    } else {
        Write-Host "[build] WARN: no se encontro la linea API_BASE en sketch.ino" -ForegroundColor Yellow
    }
}

if (Test-Path -LiteralPath $SketchSrc) {
    Update-SketchUrl -NewUrl $tunnelUrl
} else {
    Write-Host "[build] ERROR: sketch.ino no encontrado en $SketchSrc" -ForegroundColor Red
    exit 1
}

# -- 3. Prepara staging con modelo_edge.h --------------------------------------
if (-not (Test-Path -LiteralPath $ModelHdr)) {
    Write-Host "[build] ERROR: modelo_edge.h no encontrado en $ModelHdr" -ForegroundColor Red
    Write-Host "[build]   Reentrena con: ..\.venv\Scripts\python.exe ..\data_mining\proyecto_ml_completo.py" -ForegroundColor Yellow
    exit 1
}

if (Test-Path -LiteralPath $StagingDir) {
    Remove-Item -LiteralPath $StagingDir -Recurse -Force
}
New-Item -ItemType Directory -Path $StagingDir -Force | Out-Null

# Renombra sketch.ino a <carpeta>/<carpeta>.ino que es lo que arduino-cli espera
$StagingSketchName = Split-Path -Leaf $StagingDir
Copy-Item -LiteralPath $SketchSrc `
          -Destination (Join-Path $StagingDir "${StagingSketchName}.ino")
Copy-Item -LiteralPath $ModelHdr -Destination $StagingDir

# -- 4. Compila ---------------------------------------------------------------
Write-Header "Compilando para $Board"
arduino-cli compile `
    --fqbn $Fqbn `
    --build-path $BuildOutDir `
    --libraries "$env:USERPROFILE\Documents\Arduino\libraries" `
    $StagingDir

if ($LASTEXITCODE -ne 0) {
    Write-Host "[build] ERROR: la compilacion fallo." -ForegroundColor Red
    exit $LASTEXITCODE
}

# -- 5. Resumen ---------------------------------------------------------------
$elfPath = Join-Path $BuildOutDir "${StagingSketchName}.ino.elf"
$binPath = Join-Path $BuildOutDir "${StagingSketchName}.ino.bin"

if (Test-Path -LiteralPath $elfPath) {
    Write-Host ""
    Write-Host "[build] OK -- artefactos generados:" -ForegroundColor Green
    Write-Host "  ELF  : $elfPath"
    Write-Host "  BIN  : $binPath"
    Write-Host ""
    Write-Host "Para usar en Wokwi:" -ForegroundColor Cyan
    Write-Host "  1. Asegurate de que wokwi.toml apunte a $elfPath"
    Write-Host "  2. Recarga la pestana del simulador."
}
