<#
.SYNOPSIS
Runs k6 telemetry load test against Ascension Cloud (local dev or Kubernetes NodePort 30080).
#>
param(
    [string]$TargetUrl = "http://127.0.0.1:30080"
)

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "Resolve-Tools.ps1")
$Tools = Get-AscensionTools
$CloudRoot = Split-Path -Parent $PSScriptRoot

if (-not $Tools.k6) {
    throw "k6.exe not found. Run cloud\scripts\Setup-DockerAndK8s.ps1 as Administrator first."
}

$env:ASCENSION_CLOUD_URL = $TargetUrl
& $Tools.k6 run (Join-Path $CloudRoot "loadtest\k6-telemetry.js")
