function Get-WorkingToolPath {
    param(
        [Parameter(Mandatory=$true)][string]$Name,
        [string[]]$CandidatePaths = @(),
        [string[]]$TestArgs = @("--version")
    )

    $allCandidates = @($CandidatePaths)
    $cmd = Get-Command $Name -ErrorAction SilentlyContinue
    if ($cmd) {
        $allCandidates += $cmd.Source
    }

    foreach ($path in ($allCandidates | Select-Object -Unique)) {
        if (-not $path -or -not (Test-Path $path)) { continue }
        try {
            $prev = $ErrorActionPreference
            $ErrorActionPreference = "Continue"
            & $path @TestArgs 2>$null | Out-Null
            $code = $LASTEXITCODE
            $ErrorActionPreference = $prev
            if ($code -eq 0 -or $Name -eq "docker") {
                return $path
            }
        } catch {
            continue
        }
    }
    return $null
}

function Get-AscensionTools {
    $wingetKubectl = "$env:LOCALAPPDATA\Microsoft\WinGet\Packages\Kubernetes.kubectl_Microsoft.Winget.Source_8wekyb3d8bbwe\kubectl.exe"
    $kubectl = Get-WorkingToolPath -Name "kubectl" -CandidatePaths @($wingetKubectl, "D:\DevOpsTools\bin\kubectl.exe") -TestArgs @("version", "--client")
    $kind = Get-WorkingToolPath -Name "kind" -CandidatePaths @("D:\DevOpsTools\bin\kind.exe") -TestArgs @("version")
    $helm = Get-WorkingToolPath -Name "helm" -CandidatePaths @("D:\DevOpsTools\bin\helm.exe") -TestArgs @("version", "--short")
    $k6 = Get-WorkingToolPath -Name "k6" -CandidatePaths @("D:\DevOpsTools\bin\k6.exe") -TestArgs @("version")
    $docker = Get-WorkingToolPath -Name "docker" -CandidatePaths @(
        "C:\Program Files\Docker\Docker\resources\bin\docker.exe",
        "D:\Uni Stuff\Devops Assignmnent\tools\docker\docker.exe"
    ) -TestArgs @("--version")

    [PSCustomObject]@{
        kubectl = $kubectl
        kind    = $kind
        helm    = $helm
        k6      = $k6
        docker  = $docker
    }
}
