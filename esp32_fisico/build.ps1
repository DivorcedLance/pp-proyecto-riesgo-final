# =============================================================================
#  build.ps1 -- Compila y flashea el ESP32 FISICO conectado por USB
# =============================================================================
#  1. Compila con arduino-cli
#  2. Detecta automaticamente el puerto USB del ESP32
#  3. Flashea el firmware
#  4. Abre el Serial Monitor (opcional)
#
#  Requisitos:
#    - ESP32 conectado por USB
#    - Drivers CH340/CP2102 instalados
#    - arduino-cli configurado
#
#  Uso:
#    .\build.ps1               (solo compilar)
#    .\build.ps1 -Upload       (compilar + flashear)
#    .\build.ps1 -Monitor      (compilar + flashear + serial monitor)
# =============================================================================

param(
    [switch]$Upload = $false,
    [switch]$Monitor = $false
)

$ErrorActionPreference = "Stop"
$ScriptDir   = Split-Path -Parent $MyInvocation.MyCommand.Path
$SrcDir      = Join-Path $ScriptDir "src"
$BuildOutDir = Join-Path $ScriptDir "build"
$StagingDir  = Join-Path $ScriptDir "staging"

$SketchSrc = Join-Path $SrcDir "sketch.ino"

$Fqbn   = "esp32:esp32:esp32s3"
$Board  = "ESP32-S3 Dev Module"

# -- 1. Preparar staging (arduino-cli espera carpeta = sketch principal) -------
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
Write-Host "  Compilando para $Board (ESP32 FISICO)" -ForegroundColor Cyan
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
Write-Host "  BIN : $(Join-Path $BuildOutDir 'staging.ino.bin')"

# -- 3. Detectar puerto USB y flashear (opcional) -------------------------------
if ($Upload -or $Monitor) {
    Write-Host ""
    Write-Host "[upload] buscando ESP32 en puertos USB..." -ForegroundColor Cyan

    $port = $null
    $candidates = Get-CimInstance -ClassName Win32_SerialPort -ErrorAction SilentlyContinue |
                  Where-Object { $_.Name -match "USB|SER|COM" } |
                  Sort-Object Name
    foreach ($p in $candidates) {
        $deviceId = $p.PNPDeviceID
        if ($deviceId -match "CH340|CP210|FTDI|SILABS|USB") {
            $port = $p.DeviceID.Replace("\\.\", "")
            Write-Host "[upload] encontrado: $port ($deviceId)" -ForegroundColor Green
            break
        }
    }

    if (-not $port) {
        Write-Host "[upload] no se detecto ESP32 automaticamente." -ForegroundColor Yellow
        Write-Host "[upload] puertos disponibles:" -ForegroundColor Yellow
        Get-CimInstance -ClassName Win32_SerialPort -ErrorAction SilentlyContinue |
            ForEach-Object { Write-Host "  - $($_.DeviceID.Replace('\\.\','')): $($_.Name)" }
        $port = Read-Host "Escribe el puerto (ej: COM3, COM5)"
    }

    if ($port) {
        Write-Host "[upload] flasheando a $port..." -ForegroundColor Cyan
        arduino-cli upload -p $port --fqbn $Fqbn --input-dir $BuildOutDir
        if ($LASTEXITCODE -ne 0) {
            Write-Host "[upload] ERROR en flasheo" -ForegroundColor Red
            exit $LASTEXITCODE
        }
        Write-Host "[upload] OK - ESP32 flasheado" -ForegroundColor Green
    }
}

# -- 4. Abrir Serial Monitor (opcional) ---------------------------------------
if ($Monitor -and $port) {
    Write-Host ""
    Write-Host "[monitor] abriendo Serial Monitor en $port @ 115200..." -ForegroundColor Cyan
    Write-Host "[monitor] Ctrl+C para salir" -ForegroundColor Yellow
    arduino-cli monitor -p $port -c baudrate=115200
}
