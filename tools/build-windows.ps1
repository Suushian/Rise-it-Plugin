<#
.SYNOPSIS
    Repeatable personal Windows x64 Release build script for RiseIt VST3 (by SUSHIAN).
.DESCRIPTION
    Configures CMake (Visual Studio x64, static MSVC /MT runtime), builds RiseIt.vst3
    along with optional Standalone, unit tests, and offline benchmark CLI, and optionally
    runs doctest, riseit_bench, --matrix, pluginval v1.0.4 (strictness 5), and installs.
.EXAMPLE
    powershell -ExecutionPolicy Bypass -File .\tools\build-windows.ps1
.EXAMPLE
    powershell -ExecutionPolicy Bypass -File .\tools\build-windows.ps1 -RunTests -RunBench -Install
.EXAMPLE
    powershell -ExecutionPolicy Bypass -File .\tools\build-windows.ps1 -Standalone -Install -UserLocal
#>
param(
    [string]$BuildDir = "build",
    [ValidateSet("Release", "Debug", "RelWithDebInfo")]
    [string]$Config = "Release",
    [switch]$Clean,
    [switch]$Standalone,
    [switch]$RunTests,
    [switch]$RunBench,
    [switch]$RunPluginval,
    [switch]$Install,
    [switch]$UserLocal,
    [string]$InstallDestination = ""
)

$ErrorActionPreference = "Stop"

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
Push-Location $repoRoot
try {
    Write-Host "=== RiseIt v1.0.0 (by SUSHIAN) - Windows x64 Build ===" -ForegroundColor Cyan

    if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
        throw "CMake was not found in PATH. Install CMake >= 3.24 (https://cmake.org/download/) or Visual Studio C++ CMake tools."
    }

    if ($Clean -and (Test-Path $BuildDir)) {
        Write-Host "Cleaning $BuildDir ..." -ForegroundColor Yellow
        Remove-Item -Recurse -Force $BuildDir
    }

    $standaloneOpt = if ($Standalone) { "ON" } else { "OFF" }
    $testsOpt = if ($RunTests) { "ON" } else { "OFF" }
    $benchOpt = if ($RunBench) { "ON" } else { "OFF" }

    Write-Host "[1/4] Configuring CMake ($Config, x64, /MT)..." -ForegroundColor Cyan
    & cmake -S . -B $BuildDir -A x64 `
        -DRISEIT_BUILD_PLUGIN=ON `
        -DRISEIT_BUILD_STANDALONE=$standaloneOpt `
        -DRISEIT_BUILD_TESTS=$testsOpt `
        -DRISEIT_BUILD_BENCH=$benchOpt `
        -DRISEIT_FETCH_SIGNALSMITH=ON `
        -DRISEIT_COPY_PLUGIN_AFTER_BUILD=OFF
    if ($LASTEXITCODE -ne 0) { throw "CMake configure failed (exit $LASTEXITCODE)." }

    $targets = @("RiseIt_VST3")
    if ($Standalone) { $targets += "RiseIt_Standalone" }
    if ($RunTests)   { $targets += "riseit_tests" }
    if ($RunBench)   { $targets += "riseit_bench" }

    Write-Host "[2/4] Building targets: $($targets -join ', ') ..." -ForegroundColor Cyan
    & cmake --build $BuildDir --config $Config --target $targets --parallel
    if ($LASTEXITCODE -ne 0) { throw "CMake build failed (exit $LASTEXITCODE)." }

    $vst3Path = Join-Path $repoRoot "$BuildDir\RiseIt_artefacts\$Config\VST3\RiseIt.vst3"
    if (-not (Test-Path $vst3Path)) {
        throw "Expected VST3 bundle not found at: $vst3Path"
    }
    $vst3Bin = Join-Path $vst3Path "Contents\x86_64-win\RiseIt.vst3"
    if (Test-Path $vst3Bin) {
        $hash = (Get-FileHash -Algorithm SHA256 $vst3Bin).Hash
        $sizeMB = [math]::Round((Get-Item $vst3Bin).Length / 1MB, 2)
        Write-Host "Built VST3: $vst3Path ($sizeMB MB, SHA256: $hash)" -ForegroundColor Green
    }

    Write-Host "[3/4] Verification checks..." -ForegroundColor Cyan
    if ($RunTests) {
        $testsExe = Join-Path $repoRoot "$BuildDir\$Config\riseit_tests.exe"
        Write-Host "  -> Running doctest ($testsExe)..."
        & $testsExe
        if ($LASTEXITCODE -ne 0) { throw "riseit_tests failed (exit $LASTEXITCODE)." }
    }

    if ($RunBench) {
        $benchExe = Join-Path $repoRoot "$BuildDir\$Config\riseit_bench.exe"
        Write-Host "  -> Running offline DSP benchmark..."
        & $benchExe
        if ($LASTEXITCODE -ne 0) { throw "riseit_bench failed (exit $LASTEXITCODE)." }

        Write-Host "  -> Running 30-scenario representative matrix..."
        & $benchExe --matrix
        if ($LASTEXITCODE -ne 0) { throw "riseit_bench --matrix failed (exit $LASTEXITCODE)." }
    }

    if ($RunPluginval) {
        $pvDir = Join-Path $repoRoot "$BuildDir\pluginval"
        New-Item -ItemType Directory -Force -Path $pvDir | Out-Null
        $pvExe = Get-ChildItem -Path $pvDir -Recurse -Filter "pluginval.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
        if (-not $pvExe) {
            Write-Host "  -> Downloading pluginval v1.0.4..."
            $zip = Join-Path $pvDir "pluginval.zip"
            Invoke-WebRequest -Uri "https://github.com/Tracktion/pluginval/releases/download/v1.0.4/pluginval_Windows.zip" -OutFile $zip
            Expand-Archive -Force -Path $zip -DestinationPath $pvDir
            $pvExe = Get-ChildItem -Path $pvDir -Recurse -Filter "pluginval.exe" | Select-Object -First 1
        }
        Write-Host "  -> Validating with pluginval (strictness 5)..."
        & $pvExe.FullName --strictness-level 5 --timeout-ms 60000 --validate $vst3Path
        if ($LASTEXITCODE -ne 0) { throw "pluginval failed (exit $LASTEXITCODE)." }
    }

    Write-Host "[4/4] Install step..." -ForegroundColor Cyan
    if ($Install) {
        $installScript = Join-Path $PSScriptRoot "install-vst3.ps1"
        $installArgs = @{ Source = $vst3Path }
        if ($UserLocal) { $installArgs["UserLocal"] = $true }
        if (-not [string]::IsNullOrWhiteSpace($InstallDestination)) {
            $installArgs["Destination"] = $InstallDestination
        }
        & $installScript @installArgs
    } else {
        Write-Host "Skipped install (pass -Install to copy to VST3 folder automatically)." -ForegroundColor DarkGray
    }

    Write-Host "ALL DONE!" -ForegroundColor Green
}
finally {
    Pop-Location
}
