<#
.SYNOPSIS
Builds the Ascension Cloud API container and deploys the full Kubernetes + Postgres + Redis + Prometheus + Grafana stack into Kind.
#>
param(
    [switch]$SkipLoadTest
)

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "Resolve-Tools.ps1")
$Tools = Get-AscensionTools
$CloudRoot = Split-Path -Parent $PSScriptRoot

if (-not $Tools.docker) { throw "Docker CLI not found. Run cloud\scripts\Setup-DockerAndK8s.ps1 as Administrator first." }
if (-not $Tools.kind) { throw "kind.exe not found. Run cloud\scripts\Setup-DockerAndK8s.ps1 as Administrator first." }
if (-not $Tools.kubectl) { throw "Working kubectl.exe not found. Run cloud\scripts\Setup-DockerAndK8s.ps1 as Administrator first." }

$env:PATH = "$(Split-Path $Tools.docker);$(Split-Path $Tools.kubectl);$env:PATH"

Write-Host "[1/7] Checking Docker Engine..." -ForegroundColor Cyan
$prevPref = $ErrorActionPreference
$ErrorActionPreference = "Continue"
& $Tools.docker info *> $null
$dockerReady = ($LASTEXITCODE -eq 0)
$ErrorActionPreference = $prevPref
if (-not $dockerReady) {
    throw "Docker Engine is not running. Start Docker Desktop (or run Setup-DockerAndK8s.ps1 as Administrator first) and retry."
}

# Free port 30080 if local non-container backend is listening
$conn = Get-NetTCPConnection -LocalPort 30080 -State Listen -ErrorAction SilentlyContinue
if ($conn) {
    foreach ($c in $conn) {
        $proc = Get-Process -Id $c.OwningProcess -ErrorAction SilentlyContinue
        if ($proc -and $proc.ProcessName -match "python|uvicorn") {
            Write-Host "Stopping local dev Python backend PID $($proc.Id) so Kind can bind port 30080..." -ForegroundColor Yellow
            Stop-Process -Id $proc.Id -Force
        }
    }
}

Write-Host "[2/7] Building Docker image ascension-cloud-api:local..." -ForegroundColor Cyan
& $Tools.docker build -t ascension-cloud-api:local (Join-Path $CloudRoot "backend")
if ($LASTEXITCODE -ne 0) { throw "Docker build failed." }

Write-Host "[3/7] Ensuring Kind Kubernetes cluster 'ascension-cluster' exists..." -ForegroundColor Cyan
$clusters = @(& $Tools.kind get clusters)
if ($clusters -notcontains "ascension-cluster") {
    & $Tools.kind create cluster --config (Join-Path $CloudRoot "kind-config.yaml")
    if ($LASTEXITCODE -ne 0) { throw "Kind cluster creation failed." }
} else {
    Write-Host "Kind cluster 'ascension-cluster' already running." -ForegroundColor Green
}
& $Tools.kubectl config use-context kind-ascension-cluster | Out-Null

Write-Host "[4/7] Loading ascension-cloud-api:local into Kind nodes..." -ForegroundColor Cyan
& $Tools.kind load docker-image ascension-cloud-api:local --name ascension-cluster
if ($LASTEXITCODE -ne 0) { throw "Kind load docker-image failed." }

Write-Host "[5/7] Ensuring Kubernetes metrics-server (required for HPA) is installed..." -ForegroundColor Cyan
$prevPref = $ErrorActionPreference
$ErrorActionPreference = "Continue"
& $Tools.kubectl get deployment metrics-server -n kube-system *> $null
$hasMetrics = ($LASTEXITCODE -eq 0)
$ErrorActionPreference = $prevPref
if (-not $hasMetrics) {
    & $Tools.kubectl apply -f https://github.com/kubernetes-sigs/metrics-server/releases/latest/download/components.yaml
    $patchFile = [System.IO.Path]::GetTempFileName()
    Set-Content -Path $patchFile -Value '[{"op":"add","path":"/spec/template/spec/containers/0/args/-","value":"--kubelet-insecure-tls"}]' -Encoding Ascii
    & $Tools.kubectl patch deployment metrics-server -n kube-system --type=json --patch-file $patchFile
    Remove-Item $patchFile -ErrorAction SilentlyContinue
}

Write-Host "[6/7] Applying Ascension Kubernetes manifests (cloud/k8s)..." -ForegroundColor Cyan
$k8sDir = Join-Path $CloudRoot "k8s"
$dashboardFile = Join-Path $CloudRoot "observability\grafana\dashboards\ascension-devops-dashboard.json"
& $Tools.kubectl apply -f (Join-Path $k8sDir "00-namespace.yaml")
if (Test-Path $dashboardFile) {
    & $Tools.kubectl create configmap grafana-dashboards -n ascension-cloud --from-file=$dashboardFile --dry-run=client -o yaml | & $Tools.kubectl apply -f -
}
Get-ChildItem $k8sDir -Filter "*.yaml" | Sort-Object Name | ForEach-Object {
    & $Tools.kubectl apply -f $_.FullName
}

Write-Host "[7/7] Waiting for Pods to become Ready..." -ForegroundColor Cyan
& $Tools.kubectl rollout status statefulset/postgres -n ascension-cloud --timeout=360s
& $Tools.kubectl rollout status deployment/redis -n ascension-cloud --timeout=240s
& $Tools.kubectl rollout status deployment/ascension-api -n ascension-cloud --timeout=360s
& $Tools.kubectl rollout status deployment/prometheus -n ascension-cloud --timeout=360s
& $Tools.kubectl rollout status deployment/grafana -n ascension-cloud --timeout=360s

Write-Host ""
& $Tools.kubectl get pods,svc,hpa -n ascension-cloud

Write-Host ""
Write-Host "=== ASCENSION KUBERNETES STACK LIVE ===" -ForegroundColor Green
Write-Host "  Dashboard & UE Endpoint : http://127.0.0.1:30080"
Write-Host "  Prometheus UI           : http://127.0.0.1:30090"
Write-Host "  Grafana UI (admin/ascension): http://127.0.0.1:30300"

if (-not $SkipLoadTest -and $Tools.k6) {
    Write-Host ""
    Write-Host "Running quick k6 smoke test against Kubernetes..." -ForegroundColor Cyan
    & $Tools.k6 run (Join-Path $CloudRoot "loadtest\k6-telemetry.js")
}
