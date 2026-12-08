<#
.SYNOPSIS
    Installs or uninstalls the RiseIt.vst3 bundle (v1.0.0, by SUSHIAN) on Windows x64 for FL Studio 26.
.DESCRIPTION
    Copies RiseIt.vst3 cleanly into the system VST3 directory (default:
    C:\Program Files\Common Files\VST3) or the per-user VST3 directory (-UserLocal,
    no Administrator privileges required). Checks whether FL Studio is running so
    file locks do not interrupt replacement.
.EXAMPLE
    powershell -ExecutionPolicy Bypass -File .\install-vst3.ps1
.EXAMPLE
    powershell -ExecutionPolicy Bypass -File .\install-vst3.ps1 -UserLocal
.EXAMPLE
    powershell -ExecutionPolicy Bypass -File .\install-vst3.ps1 -Destination "D:\Plugins\VST3"
.EXAMPLE
    powershell -ExecutionPolicy Bypass -File .\install-vst3.ps1 -Uninstall
#>
param(
    [string]$Source = "",
    [string]$Destination = "",
    [switch]$UserLocal,
    [switch]$Uninstall,
    [switch]$Force
)

$ErrorActionPreference = "Stop"

if ([string]::IsNullOrWhiteSpace($Destination)) {
    if ($UserLocal) {
        $Destination = Join-Path $env:LOCALAPPDATA "Programs\Common\VST3"
    } else {
        $Destination = Join-Path $env:CommonProgramFiles "VST3"
    }
}

$target = Join-Path $Destination "RiseIt.vst3"

# Warn if FL Studio is currently running (loaded VST3 DLLs are locked on Windows).
$flProcs = Get-Process -Name "FL64", "FL" -ErrorAction SilentlyContinue
if ($flProcs -and -not $Force) {
    Write-Warning "FL Studio appears to be running (PID: $(($flProcs.Id) -join ', '))."
    Write-Warning "Close FL Studio before replacing RiseIt.vst3, or re-run with -Force."
    exit 2
}

if ($Uninstall) {
    if (Test-Path $target) {
        Write-Host "Removing $target ..." -ForegroundColor Yellow
        Remove-Item -Recurse -Force $target
        Write-Host "RiseIt.vst3 uninstalled cleanly." -ForegroundColor Green
    } else {
        Write-Host "Nothing to remove: $target does not exist." -ForegroundColor DarkGray
    }
    exit 0
}

if ([string]::IsNullOrWhiteSpace($Source)) {
    $candidates = @(
        (Join-Path $PSScriptRoot "RiseIt.vst3"),
        (Join-Path $PSScriptRoot "..\build\RiseIt_artefacts\Release\VST3\RiseIt.vst3"),
        (Join-Path $PSScriptRoot "..\dist\RiseIt-Windows-x64\RiseIt.vst3")
    )
    foreach ($candidate in $candidates) {
        if (Test-Path $candidate) {
            $Source = (Resolve-Path $candidate).Path
            break
        }
    }
}

if ([string]::IsNullOrWhiteSpace($Source) -or -not (Test-Path $Source)) {
    Write-Error "RiseIt.vst3 was not found. Pass -Source <path\to\RiseIt.vst3> or run tools\build-windows.ps1 first."
    exit 1
}

try {
    if (-not (Test-Path $Destination)) {
        New-Item -ItemType Directory -Force -Path $Destination | Out-Null
    }

    Write-Host "Installing RiseIt v1.1.0 (by SUSHIAN)" -ForegroundColor Cyan
    Write-Host "  From: $Source"
    Write-Host "  To:   $target"

    if (Test-Path $target) {
        Remove-Item -Recurse -Force $target
    }

    Copy-Item -Recurse -Force $Source $target
}
catch [System.UnauthorizedAccessException] {
    Write-Error "Access denied writing to '$Destination'. Run PowerShell as Administrator, OR re-run with -UserLocal (no admin required)."
    exit 5
}

$installedBin = Join-Path $target "Contents\x86_64-win\RiseIt.vst3"
if (Test-Path $installedBin) {
    $sha = (Get-FileHash -Algorithm SHA256 $installedBin).Hash
    $sizeMB = [math]::Round((Get-Item $installedBin).Length / 1MB, 2)
    Write-Host "  Size: $sizeMB MB | SHA256: $sha" -ForegroundColor DarkGray
}

Write-Host ""
Write-Host "Installed successfully!" -ForegroundColor Green
Write-Host "Next step: Open FL Studio 26 -> Options -> Manage plugins -> Find installed plugins (search: RiseIt, Vendor: SUSHIAN)."
