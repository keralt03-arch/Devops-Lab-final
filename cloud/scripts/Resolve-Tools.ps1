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

function Find-ToolCandidates {
    param(
        [Parameter(Mandatory=$true)][string]$ExeName,
        [string[]]$ExtraPaths = @()
    )

    $results = @()
    $wingetLink = Join-Path "$env:LOCALAPPDATA\Microsoft\WinGet\Links" $ExeName
    if (Test-Path $wingetLink) { $results += $wingetLink }

    $wingetPkgsDir = "$env:LOCALAPPDATA\Microsoft\WinGet\Packages"
    if (Test-Path $wingetPkgsDir) {
        $found = Get-ChildItem -Path $wingetPkgsDir -Recurse -Filter $ExeName -ErrorAction SilentlyContinue | Select-Object -ExpandProperty FullName
        if ($found) { $results += $found }
    }

    $chocoPath = Join-Path "C:\ProgramData\chocolatey\bin" $ExeName
    if (Test-Path $chocoPath) { $results += $chocoPath }

    $results += $ExtraPaths
    return ($results | Where-Object { $_ } | Select-Object -Unique)
}

function Get-AscensionTools {
    $kubectlCandidates = Find-ToolCandidates -ExeName "kubectl.exe" -ExtraPaths @(
        "C:\Program Files\Docker\Docker\resources\bin\kubectl.exe",
        "D:\DevOpsTools\bin\kubectl.exe"
    )
    $kindCandidates = Find-ToolCandidates -ExeName "kind.exe" -ExtraPaths @(
        "D:\DevOpsTools\bin\kind.exe"
    )
    $helmCandidates = Find-ToolCandidates -ExeName "helm.exe" -ExtraPaths @(
        "D:\DevOpsTools\bin\helm.exe"
    )
    $k6Candidates = Find-ToolCandidates -ExeName "k6.exe" -ExtraPaths @(
        "C:\Program Files\k6\k6.exe",
        "D:\DevOpsTools\bin\k6.exe"
    )
    $dockerCandidates = @(
        "C:\Program Files\Docker\Docker\resources\bin\docker.exe",
        "D:\Uni Stuff\Devops Assignmnent\tools\docker\docker.exe"
    )

    $kubectl = Get-WorkingToolPath -Name "kubectl" -CandidatePaths $kubectlCandidates -TestArgs @("version", "--client")
    $kind    = Get-WorkingToolPath -Name "kind"    -CandidatePaths $kindCandidates    -TestArgs @("version")
    $helm    = Get-WorkingToolPath -Name "helm"    -CandidatePaths $helmCandidates    -TestArgs @("version", "--short")
    $k6      = Get-WorkingToolPath -Name "k6"      -CandidatePaths $k6Candidates      -TestArgs @("version")
    $docker  = Get-WorkingToolPath -Name "docker"  -CandidatePaths $dockerCandidates  -TestArgs @("--version")

    [PSCustomObject]@{
        kubectl = $kubectl
        kind    = $kind
        helm    = $helm
        k6      = $k6
        docker  = $docker
    }
}
