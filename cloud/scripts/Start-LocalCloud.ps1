<#
.SYNOPSIS
Starts the Ascension Cloud Backend & Dashboard locally on http://127.0.0.1:30080 (SQLite mode) for immediate UE 5.8 testing.
#>
param(
    [switch]$Stop,
    [int]$Port = 30080
)

$ErrorActionPreference = "Stop"
$CloudRoot = Split-Path -Parent $PSScriptRoot
$BackendDir = Join-Path $CloudRoot "backend"
$VenvPython = Join-Path $BackendDir ".venv\Scripts\python.exe"
$LogFile = Join-Path $BackendDir "data\local-backend.log"

$existing = Get-NetTCPConnection -LocalPort $Port -State Listen -ErrorAction SilentlyContinue
if ($existing) {
    if ($Stop) {
        foreach ($c in $existing) {
            Stop-Process -Id $c.OwningProcess -Force -ErrorAction SilentlyContinue
        }
        Write-Host "Stopped local backend on port $Port."
        exit 0
    }
    Write-Host "Port $Port is already listening (PID $($existing[0].OwningProcess))."
    exit 0
}

if ($Stop) {
    Write-Host "Nothing listening on port $Port."
    exit 0
}

if (-not (Test-Path $VenvPython)) {
    throw "Missing venv python at $VenvPython. Run python -m venv and pip install -r requirements.txt first."
}

New-Item -ItemType Directory -Path (Split-Path -Parent $LogFile) -Force | Out-Null

Start-Process -FilePath $VenvPython `
    -ArgumentList "-m", "uvicorn", "app.main:app", "--host", "127.0.0.1", "--port", "$Port" `
    -WorkingDirectory $BackendDir `
    -WindowStyle Hidden `
    -RedirectStandardOutput $LogFile `
    -RedirectStandardError (Join-Path $BackendDir "data\local-backend.err.log")

$deadline = (Get-Date).AddSeconds(15)
while ((Get-Date) -lt $deadline) {
    try {
        $resp = Invoke-RestMethod -Uri "http://127.0.0.1:$Port/healthz" -TimeoutSec 2
        if ($resp.status -eq "ok") {
            Write-Host "Ascension Cloud Backend started on http://127.0.0.1:$Port" -ForegroundColor Green
            exit 0
        }
    } catch {
        Start-Sleep -Milliseconds 300
    }
}
throw "Backend failed to start on port $Port within 15s. Check $LogFile"
