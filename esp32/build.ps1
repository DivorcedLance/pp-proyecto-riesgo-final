# =============================================================================
#  build.ps1 -- Compila el firmware del ESP32 (Wokwi / hardware fisico)
# =============================================================================
#  1. Lee la URL de Convex desde `convex_url.txt` (1 sola linea).
#  2. La inyecta en `src/secrets.h` reemplazando `#define CONVEX_URL "..."`.
#  3. Compila con arduino-cli hacia esp32:esp32:esp32doit-devkit-v1.
#  4. Genera los artefactos (staging.ino.elf + staging.ino.bin) en ./build/ .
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
    [string]$UrlFile = "convex_url.txt"
)

$ErrorActionPreference = "Stop"
$ScriptDir   = Split-Path -Parent $MyInvocation.MyCommand.Path
$SrcDir      = Join-Path $ScriptDir "src"
$BuildOutDir = Join-Path $ScriptDir "build"
$StagingDir  = Join-Path $ScriptDir "staging"
$ModelHdr    = Join-Path $SrcDir   "modelo_edge.h"
$UrlFile     = Join-Path $ScriptDir $UrlFile
$SketchSrc   = Join-Path $SrcDir "sketch.ino"
$SecretsSrc  = Join-Path $SrcDir "secrets.h"

$Fqbn   = "esp32:esp32:esp32doit-devkit-v1"
$Board  = "ESP32 Dev Module"

function Write-Header([string]$msg) {
    Write-Host ""
    Write-Host "===============================================================" -ForegroundColor Cyan
    Write-Host "  $msg" -ForegroundColor Cyan
    Write-Host "===============================================================" -ForegroundColor Cyan
}

# -- 1. Lee la URL de Convex --------------------------------------------------
$convexUrl = ""
if (Test-Path -LiteralPath $UrlFile) {
    $convexUrl = (Get-Content -LiteralPath $UrlFile -TotalCount 1).Trim()
} else {
    Write-Host "[build] WARN: $UrlFile no existe. Creando uno placeholder." -ForegroundColor Yellow
    Set-Content -LiteralPath $UrlFile -Value "https://your-deployment.convex.site"
    $convexUrl = "https://your-deployment.convex.site"
}

if ($convexUrl -notmatch "^https?://") {
    Write-Host "[build] ERROR: la URL en $UrlFile no es valida ('$convexUrl')" -ForegroundColor Red
    exit 1
}

Write-Host "[build] Convex URL: $convexUrl"

# -- 2. Inyecta la URL en src/secrets.h ----------------------------------------
function Update-SecretsUrl {
    param([string]$NewUrl)
    if (-not (Test-Path -LiteralPath $SecretsSrc)) {
        $example = Join-Path $SrcDir "secrets.h.example"
        if (Test-Path -LiteralPath $example) {
            Copy-Item -LiteralPath $example -Destination $SecretsSrc
            Write-Host "[build] secrets.h creado desde .example" -ForegroundColor Cyan
        } else {
            Write-Host "[build] ERROR: no existe secrets.h ni secrets.h.example" -ForegroundColor Red
            exit 1
        }
    }
    $lines = Get-Content -LiteralPath $SecretsSrc
    $found = $false
    for ($i = 0; $i -lt $lines.Count; $i++) {
        if ($lines[$i] -match '^\s*#\s*define\s+CONVEX_URL\s+"[^"]*"\s*$') {
            $lines[$i] = "#define CONVEX_URL `"$NewUrl`""
            $found = $true
            break
        }
    }
    if ($found) {
        Set-Content -LiteralPath $SecretsSrc -Value $lines
        Write-Host "[build] secrets.h actualizado: CONVEX_URL = $NewUrl" -ForegroundColor Cyan
    } else {
        Write-Host "[build] WARN: no se encontro la linea CONVEX_URL en secrets.h" -ForegroundColor Yellow
    }
}

# -- 3. Verifica archivos necesarios ------------------------------------------
if (-not (Test-Path -LiteralPath $SketchSrc)) {
    Write-Host "[build] ERROR: sketch.ino no encontrado en $SketchSrc" -ForegroundColor Red
    exit 1
}
if (-not (Test-Path -LiteralPath $ModelHdr)) {
    Write-Host "[build] ERROR: modelo_edge.h no encontrado en $ModelHdr" -ForegroundColor Red
    Write-Host "[build]   Reentrena con: ..\.venv\Scripts\python.exe ..\data_mining\scripts\exportar_a_c.py" -ForegroundColor Yellow
    exit 1
}

Update-SecretsUrl -NewUrl $convexUrl

# -- 4. Prepara staging -------------------------------------------------------
if (Test-Path -LiteralPath $StagingDir) {
    Remove-Item -LiteralPath $StagingDir -Recurse -Force
}
New-Item -ItemType Directory -Path $StagingDir -Force | Out-Null

# arduino-cli espera que el sketch se llame "<carpeta>/<carpeta>.ino".
# El sketch.ino original es un wrapper de 1 linea; copiamos TODO src/ a staging/
# y renombramos sketch.ino -> staging.ino. Arduino junta los .ino del directorio.
$StagingSketchName = Split-Path -Leaf $StagingDir
Get-ChildItem -LiteralPath $SrcDir -File | Where-Object {
    $_.Name -ne "secrets.h.example" -and $_.Name -ne "secrets.h"
} | ForEach-Object {
    Copy-Item -LiteralPath $_.FullName -Destination $StagingDir
}
# Renombrar sketch.ino a staging.ino
if (Test-Path -LiteralPath (Join-Path $StagingDir "sketch.ino")) {
    Rename-Item -LiteralPath (Join-Path $StagingDir "sketch.ino") `
                -NewName "${StagingSketchName}.ino"
}
# Copiar secrets.h (generado o el del usuario)
if (Test-Path -LiteralPath $SecretsSrc) {
    Copy-Item -LiteralPath $SecretsSrc -Destination $StagingDir
}

# -- 5. Compila ---------------------------------------------------------------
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

# -- 6. Resumen ---------------------------------------------------------------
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
