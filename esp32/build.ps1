# =============================================================================
#  build.ps1 -- Compila el firmware para Wokwi (ESP32 DevKit V1)
# =============================================================================
#  Genera build/staging.ino.elf que Wokwi carga al iniciar la simulacion.
#
#  Requisitos:
#    - arduino-cli instalado
#    - Core esp32 instalado (`arduino-cli core install esp32:esp32`)
#
#  Uso:
#    .\build.ps1
# =============================================================================

param()

$ErrorActionPreference = "Stop"
$ScriptDir   = Split-Path -Parent $MyInvocation.MyCommand.Path
$SrcDir      = Join-Path $ScriptDir "src"
$BuildOutDir = Join-Path $ScriptDir "build"
$StagingDir  = Join-Path $ScriptDir "staging"

$SketchSrc = Join-Path $SrcDir "sketch.ino"

# ESP32 DevKit V1 (Wokwi usa este; el codigo tambien funciona en S3)
$Fqbn  = "esp32:esp32:esp32doit-devkit-v1"
$Board = "ESP32 Dev Module"

# -- 1. Preparar staging (arduino-cli espera carpeta = sketch principal) ----
if (Test-Path -LiteralPath $StagingDir) {
    Remove-Item -LiteralPath $StagingDir -Recurse -Force
}
New-Item -ItemType Directory -Path $StagingDir -Force | Out-Null

$StagingSketchName = Split-Path -Leaf $StagingDir
Get-ChildItem -LiteralPath $SrcDir -File | ForEach-Object {
    Copy-Item -LiteralPath $_.FullName -Destination $StagingDir
}
if (Test-Path -LiteralPath (Join-Path $StagingDir "sketch.ino")) {
    Rename-Item -LiteralPath (Join-Path $StagingDir "sketch.ino") `
                -NewName "${StagingSketchName}.ino"
}

# -- 2. Compilar ---------------------------------------------------------------
Write-Host ""
Write-Host "===============================================================" -ForegroundColor Cyan
Write-Host "  Compilando para $Board (Wokwi)" -ForegroundColor Cyan
Write-Host "===============================================================" -ForegroundColor Cyan
arduino-cli compile `
    --fqbn $Fqbn `
    --build-path $BuildOutDir `
    --libraries "$env:USERPROFILE\Documents\Arduino\libraries" `
    $StagingDir

if ($LASTEXITCODE -ne 0) {
    Write-Host "[build] ERROR: la compilacion fallo." -ForegroundColor Red
    exit $LASTEXITCODE
}

Write-Host ""
Write-Host "[build] compilacion OK" -ForegroundColor Green
Write-Host "  ELF : $(Join-Path $BuildOutDir 'staging.ino.elf')"
Write-Host ""
Write-Host "  Ahora abre https://wokwi.com y carga este proyecto (diagram.json)." -ForegroundColor Yellow
