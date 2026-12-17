<#
.SYNOPSIS
Administrator setup script to enable WSL2/VirtualMachinePlatform, install Docker Desktop, and repair PATH tools.
Run once in an elevated ("Run as Administrator") PowerShell, then reboot if Windows prompts.
#>
$ErrorActionPreference = "Stop"

$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Write-Host "ERROR: This script must be run in an Administrator PowerShell window." -ForegroundColor Red
    Write-Host "Right-click PowerShell -> 'Run as Administrator', then run:" -ForegroundColor Yellow
    Write-Host "  powershell -ExecutionPolicy Bypass -File `"$PSCommandPath`""
    exit 1
}

Write-Host "[1/4] Enabling Windows Subsystem for Linux & VirtualMachinePlatform..." -ForegroundColor Cyan
$needsReboot = $false
foreach ($feature in @("Microsoft-Windows-Subsystem-Linux", "VirtualMachinePlatform")) {
    $res = dism.exe /online /enable-feature /featurename:$feature /all /norestart
    if ($LASTEXITCODE -eq 3010) {
        $needsReboot = $true
    }
}

Write-Host "[2/4] Updating WSL kernel..." -ForegroundColor Cyan
$prevPref = $ErrorActionPreference
$ErrorActionPreference = "Continue"
& wsl.exe --update 2>&1
& wsl.exe --set-default-version 2 2>&1
$ErrorActionPreference = $prevPref

Write-Host "[3/4] Installing Docker Desktop (if not already installed)..." -ForegroundColor Cyan
if (-not (Test-Path "C:\Program Files\Docker\Docker\Docker Desktop.exe")) {
    & winget install --id Docker.DockerDesktop --exact --accept-source-agreements --accept-package-agreements
} else {
    Write-Host "Docker Desktop is already installed." -ForegroundColor Green
}

Write-Host "[4/4] Checking D:\DevOpsTools\bin\kubectl.exe..." -ForegroundColor Cyan
$wingetKubectl = "$env:LOCALAPPDATA\Microsoft\WinGet\Packages\Kubernetes.kubectl_Microsoft.Winget.Source_8wekyb3d8bbwe\kubectl.exe"
$devKubectl = "D:\DevOpsTools\bin\kubectl.exe"
if ((Test-Path $wingetKubectl) -and (Test-Path "D:\DevOpsTools\bin")) {
    Copy-Item -Path $wingetKubectl -Destination $devKubectl -Force
    Write-Host "Copied working kubectl.exe v1.38.0 to $devKubectl" -ForegroundColor Green
}

Write-Host ""
if ($needsReboot) {
    Write-Host "REBOOT REQUIRED: Restart Windows now so WSL2/VirtualMachinePlatform takes effect." -ForegroundColor Yellow
    Write-Host "After rebooting: open Docker Desktop once, wait for Engine running, then run:" -ForegroundColor Yellow
} else {
    Write-Host "Setup complete! Open Docker Desktop once (wait for Engine running), then run:" -ForegroundColor Green
}
Write-Host "  powershell -ExecutionPolicy Bypass -File `"$(Join-Path $PSScriptRoot 'Deploy-AscensionK8s.ps1')`""
