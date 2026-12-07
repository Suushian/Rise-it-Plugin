<#
.SYNOPSIS
    Installs the built RiseIt.vst3 bundle on Windows x64 for FL Studio 26.
.EXAMPLE
    powershell -ExecutionPolicy Bypass -File .\install-vst3.ps1
.EXAMPLE
    powershell -ExecutionPolicy Bypass -File .\install-vst3.ps1 -Destination "D:\Plugins\VST3"
#>
param(
    [string]$Source = "",
    [string]$Destination = "$env:CommonProgramFiles\VST3"
)

$ErrorActionPreference = "Stop"

if ([string]::IsNullOrWhiteSpace($Source)) {
    $candidates = @(
        (Join-Path $PSScriptRoot "RiseIt.vst3"),
        (Join-Path $PSScriptRoot "..\build\RiseIt_artefacts\Release\VST3\RiseIt.vst3")
    )
    foreach ($candidate in $candidates) {
        if (Test-Path $candidate) {
            $Source = (Resolve-Path $candidate).Path
            break
        }
    }
}

if ([string]::IsNullOrWhiteSpace($Source) -or -not (Test-Path $Source)) {
    Write-Error "RiseIt.vst3 was not found. Pass -Source <path\to\RiseIt.vst3> or build Release first."
    exit 1
}

if (-not (Test-Path $Destination)) {
    New-Item -ItemType Directory -Force -Path $Destination | Out-Null
}

$target = Join-Path $Destination "RiseIt.vst3"
Write-Host "Installing RiseIt.vst3"
Write-Host "  From: $Source"
Write-Host "  To:   $target"

if (Test-Path $target) {
    Remove-Item -Recurse -Force $target
}

Copy-Item -Recurse -Force $Source $target
Write-Host "Done. Now open FL Studio 26 -> Plugin Manager -> Find installed plugins." -ForegroundColor Green
