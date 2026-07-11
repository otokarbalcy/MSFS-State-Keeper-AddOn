param(
    [switch]$CoreOnly,
    [switch]$WithEfb,
    [ValidateSet("Debug", "Release")]
    [string]$Configuration = "Release"
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$out = Join-Path $root "out"
$coreBuild = Join-Path $out "core"

if ($CoreOnly -and $WithEfb) {
    throw "CoreOnly and WithEfb cannot be used together."
}

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path -LiteralPath $vswhere)) {
    throw "Visual Studio Installer (vswhere.exe) was not found."
}
$hostVsRoot = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $hostVsRoot) {
    throw "Visual Studio with Desktop development with C++ was not found."
}
$vcvars = Join-Path $hostVsRoot "VC\Auxiliary\Build\vcvars64.bat"
$cmake = Join-Path $hostVsRoot "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$ninja = Join-Path $hostVsRoot "Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"

$coreCommand = 'call "{0}" && "{1}" -S "{2}" -B "{3}" -G Ninja -DCMAKE_MAKE_PROGRAM="{4}" -DCMAKE_BUILD_TYPE={5} && "{1}" --build "{3}" && "{1}" --build "{3}" --target test' -f $vcvars, $cmake, $root, $coreBuild, $ninja, $Configuration
& cmd.exe /d /s /c $coreCommand
if ($LASTEXITCODE -ne 0) {
    throw "Host-native core build or tests failed with exit code $LASTEXITCODE."
}

& node (Join-Path $root "Tests\efb_client_tests.mjs")
if ($LASTEXITCODE -ne 0) {
    throw "EFB CommBus client tests failed with exit code $LASTEXITCODE."
}

if ($CoreOnly) {
    Write-Host "Core build and tests completed."
    exit 0
}

$sdk = $env:MSFS2024_SDK
if (-not $sdk) {
    $sdk = [Environment]::GetEnvironmentVariable("MSFS2024_SDK", "Machine")
}
if (-not $sdk) {
    $sdk = [Environment]::GetEnvironmentVariable("MSFS2024_SDK", "User")
}
if (-not $sdk) {
    throw "MSFS2024_SDK is not set in the process, user, or machine environment. Install the current MSFS 2024 SDK; the legacy MSFS_SDK is intentionally not accepted."
}
$sdk = [System.IO.Path]::GetFullPath($sdk)
if (-not $sdk.EndsWith([string][System.IO.Path]::DirectorySeparatorChar)) {
    $sdk += [System.IO.Path]::DirectorySeparatorChar
}
$env:MSFS2024_SDK = $sdk
$required = @(
    (Join-Path $sdk "WASM\include\MSFS\MSFS_CommBus.h"),
    (Join-Path $sdk "WASM\include\MSFS\MSFS_Vars.h"),
    (Join-Path $sdk "WASM\WasmVersions\MSFS_WasmVersions.a")
)
foreach ($path in $required) {
    if (-not (Test-Path -LiteralPath $path)) {
        throw "The configured MSFS2024_SDK is not a current MSFS 2024 SDK; missing: $path"
    }
}

$wasmVsRoot = & $vswhere -products Microsoft.VisualStudio.Product.Community -version "[16.0,17.0)" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $wasmVsRoot) {
    throw "Visual Studio 2019 Community with Desktop development with C++ was not found. The MSFS 2024 WASM toolset is installed only for Visual Studio 2019."
}
$wasmToolset = Join-Path $wasmVsRoot "MSBuild\Microsoft\VC\v160\Platforms\MSFS\PlatformToolsets\MSFS2024\Toolset.props"
if (-not (Test-Path -LiteralPath $wasmToolset)) {
    throw "The MSFS 2024 WASM toolset is not installed in Visual Studio 2019: $wasmToolset"
}
$msbuild = Join-Path $wasmVsRoot "MSBuild\Current\Bin\MSBuild.exe"
$wasmProject = Join-Path $root "Sources\Wasm\StateKeeperWasm.vcxproj"
& $msbuild $wasmProject /m /p:Configuration=$Configuration /p:Platform=MSFS
if ($LASTEXITCODE -ne 0) {
    throw "MSFS 2024 WASM build failed with exit code $LASTEXITCODE."
}

$wasm = Join-Path $out "wasm\$Configuration\msfs-state-keeper.wasm"
if (-not (Test-Path -LiteralPath $wasm)) {
    throw "WASM build completed without the expected artifact: $wasm"
}
$moduleDirectory = Join-Path $root "PackageSources\modules"
New-Item -ItemType Directory -Force $moduleDirectory | Out-Null
Copy-Item -LiteralPath $wasm -Destination (Join-Path $moduleDirectory "msfs-state-keeper.wasm") -Force
Write-Host "WASM build completed."

if ($WithEfb) {
    & (Join-Path $root "Sources\Efb\build.ps1")
}
