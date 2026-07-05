# =============================================================================
#  stop.ps1 -- Detiene el Flask si esta corriendo en :5000
# =============================================================================

$ErrorActionPreference = "SilentlyContinue"
$conn = Get-NetTCPConnection -LocalPort 5000 -State Listen -ErrorAction SilentlyContinue
if ($conn) {
    $proc = Get-Process -Id $conn.OwningProcess -ErrorAction SilentlyContinue
    if ($proc) {
        Write-Host "Deteniendo PID $($proc.Id) ($($proc.ProcessName))..." -ForegroundColor Cyan
        Stop-Process -Id $proc.Id -Force
        Write-Host "OK puerto 5000 liberado" -ForegroundColor Green
    } else {
        Write-Host "No se encontro el proceso." -ForegroundColor Yellow
    }
} else {
    Write-Host "Nada esta escuchando en :5000" -ForegroundColor DarkGray
}
