<#
.SYNOPSIS
Cleanly closes any running Ascension Unreal Editor, builds AscensionEditor, and relaunches the project.
#>
[CmdletBinding()]
param(
    [switch]$NoBuild,
    [switch]$NoLaunch,
    [switch]$SkipSave,
    [switch]$WaitReady,
    [int]$WaitExitSeconds = 25,
    [int]$WaitReadySeconds = 90
)

$ErrorActionPreference = "Stop"

$ProjectRoot = Split-Path -Parent $PSScriptRoot
$ProjectFile = Join-Path $ProjectRoot "Ascension.uproject"
$EngineRoot  = "C:\Program Files\Epic Games\UE_5.8"
$EditorExe   = Join-Path $EngineRoot "Engine\Binaries\Win64\UnrealEditor.exe"
$BuildBat    = Join-Path $EngineRoot "Engine\Build\BatchFiles\Build.bat"
$UePython    = Join-Path $EngineRoot "Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
$RemotePy    = Join-Path $PSScriptRoot "ue_remote.py"

function Get-AscensionEditorProcesses {
    Get-CimInstance Win32_Process -Filter "Name = 'UnrealEditor.exe'" -ErrorAction SilentlyContinue |
        Where-Object { $_.CommandLine -like "*Ascension*" }
}

$running = @(Get-AscensionEditorProcesses)
if ($running.Count -gt 0) {
    Write-Host "Found $($running.Count) running Ascension editor process(es)..."

    if (-not $SkipSave -and (Test-Path $UePython) -and (Test-Path $RemotePy)) {
        Write-Host "Attempting graceful save & quit via UE Python Remote Execution..."
        $prevPref = $ErrorActionPreference
        $ErrorActionPreference = "Continue"
        & $UePython $RemotePy --save-and-quit --timeout 4 2>$null | Out-Null
        $ErrorActionPreference = $prevPref
    }

    $deadline = (Get-Date).AddSeconds($WaitExitSeconds)
    while ((Get-AscensionEditorProcesses) -and (Get-Date) -lt $deadline) {
        Start-Sleep -Milliseconds 300
    }

    $remaining = @(Get-AscensionEditorProcesses)
    if ($remaining.Count -gt 0) {
        foreach ($proc in $remaining) {
            Write-Host "Sending graceful close (WM_CLOSE) to UnrealEditor PID $($proc.ProcessId)..."
            $prevPref = $ErrorActionPreference
            $ErrorActionPreference = "Continue"
            & taskkill /PID $proc.ProcessId 2>$null | Out-Null
            $ErrorActionPreference = $prevPref
        }
        $deadline = (Get-Date).AddSeconds($WaitExitSeconds)
        while ((Get-AscensionEditorProcesses) -and (Get-Date) -lt $deadline) {
            Start-Sleep -Milliseconds 300
        }
    }

    $stillRunning = @(Get-AscensionEditorProcesses)
    if ($stillRunning.Count -gt 0) {
        $pids = ($stillRunning | ForEach-Object { $_.ProcessId }) -join ", "
        throw "UnrealEditor (PID $pids) did not exit cleanly within ${WaitExitSeconds}s (check for an open Save dialog)."
    }

    # Wait briefly for LiveCodingConsole child process to release any handles.
    Start-Sleep -Seconds 1
}

if (-not $NoBuild) {
    Write-Host "Building AscensionEditor Win64 Development..."
    $prevPref = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    & $BuildBat AscensionEditor Win64 Development $ProjectFile -WaitMutex
    $buildExit = $LASTEXITCODE
    $ErrorActionPreference = $prevPref
    if ($buildExit -ne 0) {
        throw "Build failed with exit code $buildExit."
    }
}

if (-not $NoLaunch) {
    Write-Host "Launching UnrealEditor directly into $ProjectFile..."
    Start-Process -FilePath $EditorExe -ArgumentList ('"' + $ProjectFile + '"')

    if ($WaitReady) {
        Write-Host "Waiting up to ${WaitReadySeconds}s for Unreal Editor Remote Python..."
        $readyDeadline = (Get-Date).AddSeconds($WaitReadySeconds)
        $connected = $false
        while ((Get-Date) -lt $readyDeadline) {
            $prevPref = $ErrorActionPreference
            $ErrorActionPreference = "Continue"
            & $UePython $RemotePy --ping --timeout 2 2>$null
            $pingExit = $LASTEXITCODE
            $ErrorActionPreference = $prevPref
            if ($pingExit -eq 0) {
                $connected = $true
                break
            }
            Start-Sleep -Seconds 2
        }
        if (-not $connected) {
            Write-Warning "Editor launched, but Remote Python did not respond within ${WaitReadySeconds}s (editor may still be compiling shaders or loading)."
        }
    }
}
