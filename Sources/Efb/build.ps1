param(
    [switch]$RefreshSdk,
    [switch]$RestoreDependencies
)

$ErrorActionPreference = "Stop"
$root = [System.IO.Path]::GetFullPath((Split-Path -Parent $MyInvocation.MyCommand.Path))
$addonRoot = [System.IO.Path]::GetFullPath((Join-Path $root "..\.."))
$prepare = Join-Path $root "prepare_sdk.ps1"
$sdkApi = Join-Path $root ".sdk\efb_api\package.json"

if ($RefreshSdk -or -not (Test-Path -LiteralPath $sdkApi)) {
    & $prepare
    $RestoreDependencies = $true
}

$npm = Get-Command npm.cmd -ErrorAction SilentlyContinue
if (-not $npm) {
    throw "npm.cmd was not found. Install Node.js 18.12 or newer."
}

$nodeModules = Join-Path $root "node_modules"
Push-Location $root
try {
    if ($RestoreDependencies -or -not (Test-Path -LiteralPath $nodeModules)) {
        & $npm.Source ci
        if ($LASTEXITCODE -ne 0) {
            throw "EFB npm dependency restore failed with exit code $LASTEXITCODE."
        }
    }

    & $npm.Source run build
    if ($LASTEXITCODE -ne 0) {
        throw "EFB TypeScript/build pipeline failed with exit code $LASTEXITCODE."
    }
} finally {
    Pop-Location
}

$dist = Join-Path $root "dist"
$entry = Join-Path $dist "StateKeeperApp.js"
if (-not (Test-Path -LiteralPath $entry)) {
    throw "EFB build completed without the expected artifact: $entry"
}

$packageSources = [System.IO.Path]::GetFullPath((Join-Path $addonRoot "PackageSources"))
$stagedApp = [System.IO.Path]::GetFullPath((Join-Path $packageSources "html_ui\efb_ui\efb_apps\MSFSStateKeeper"))
if (-not $stagedApp.StartsWith($packageSources + [System.IO.Path]::DirectorySeparatorChar, [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "Unsafe EFB package staging path: $stagedApp"
}
if (Test-Path -LiteralPath $stagedApp) {
    Remove-Item -LiteralPath $stagedApp -Recurse -Force
}
New-Item -ItemType Directory -Force $stagedApp | Out-Null
Copy-Item -Path (Join-Path $dist "*") -Destination $stagedApp -Recurse -Force
Write-Host "EFB build staged under $stagedApp"
