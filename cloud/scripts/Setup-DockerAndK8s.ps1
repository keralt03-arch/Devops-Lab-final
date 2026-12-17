<#
.SYNOPSIS
Administrator setup script to enable WSL2/VirtualMachinePlatform, install Docker Desktop, and install Kubernetes/load-test CLI tools via WinGet.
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

Write-Host "[1/5] Enabling Windows Subsystem for Linux & VirtualMachinePlatform..." -ForegroundColor Cyan
$needsReboot = $false
foreach ($feature in @("Microsoft-Windows-Subsystem-Linux", "VirtualMachinePlatform")) {
    dism.exe /online /enable-feature /featurename:$feature /all /norestart
    if ($LASTEXITCODE -eq 3010) {
        $needsReboot = $true
    }
}

Write-Host "[2/5] Updating WSL kernel..." -ForegroundColor Cyan
$prevPref = $ErrorActionPreference
$ErrorActionPreference = "Continue"
& wsl.exe --update 2>&1
& wsl.exe --set-default-version 2 2>&1
$ErrorActionPreference = $prevPref

Write-Host "[3/5] Installing Docker Desktop (if not already installed)..." -ForegroundColor Cyan
if (-not (Test-Path "C:\Program Files\Docker\Docker\Docker Desktop.exe")) {
    & winget install --id Docker.DockerDesktop --exact --accept-source-agreements --accept-package-agreements
} else {
    Write-Host "Docker Desktop is already installed." -ForegroundColor Green
}

Write-Host "[4/5] Installing kubectl, kind, helm, and k6 via WinGet (if missing)..." -ForegroundColor Cyan
. (Join-Path $PSScriptRoot "Resolve-Tools.ps1")
$CurrentTools = Get-AscensionTools
$cliPackages = @(
    @{ Key = "kubectl"; Id = "Kubernetes.kubectl"; Label = "kubectl" },
    @{ Key = "kind";    Id = "Kubernetes.kind";    Label = "kind" },
    @{ Key = "helm";    Id = "Helm.Helm";          Label = "Helm" },
    @{ Key = "k6";      Id = "GrafanaLabs.k6";     Label = "k6" }
)
foreach ($pkg in $cliPackages) {
    if ($CurrentTools.($pkg.Key)) {
        Write-Host "$($pkg.Label) already installed: $($CurrentTools.($pkg.Key))" -ForegroundColor Green
    } else {
        Write-Host "Installing $($pkg.Label) ($($pkg.Id))..." -ForegroundColor Yellow
        $prevPref = $ErrorActionPreference
        $ErrorActionPreference = "Continue"
        & winget install --id $pkg.Id --exact --accept-source-agreements --accept-package-agreements
        $ErrorActionPreference = $prevPref
    }
}

Write-Host "[5/5] Checking optional local D:\DevOpsTools\bin\kubectl.exe..." -ForegroundColor Cyan
$wingetKubectl = "$env:LOCALAPPDATA\Microsoft\WinGet\Packages\Kubernetes.kubectl_Microsoft.Winget.Source_8wekyb3d8bbwe\kubectl.exe"
$devKubectl = "D:\DevOpsTools\bin\kubectl.exe"
if ((Test-Path $wingetKubectl) -and (Test-Path "D:\DevOpsTools\bin")) {
    Copy-Item -Path $wingetKubectl -Destination $devKubectl -Force
    Write-Host "Copied working kubectl.exe to $devKubectl" -ForegroundColor Green
}

Write-Host ""
if ($needsReboot) {
    Write-Host "REBOOT REQUIRED: Restart Windows now so WSL2/VirtualMachinePlatform takes effect." -ForegroundColor Yellow
    Write-Host "After rebooting: open Docker Desktop once, wait for Engine running, then run:" -ForegroundColor Yellow
} else {
    Write-Host "Setup complete! Open Docker Desktop once (wait for Engine running), then run:" -ForegroundColor Green
}
Write-Host "  powershell -ExecutionPolicy Bypass -File `"$(Join-Path $PSScriptRoot 'Deploy-AscensionK8s.ps1')`""
