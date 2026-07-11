param(
    [string]$SdkRoot
)

$ErrorActionPreference = "Stop"
$root = [System.IO.Path]::GetFullPath((Split-Path -Parent $MyInvocation.MyCommand.Path))

if (-not $SdkRoot) {
    $SdkRoot = $env:MSFS2024_SDK
}
if (-not $SdkRoot) {
    $SdkRoot = [Environment]::GetEnvironmentVariable("MSFS2024_SDK", "Machine")
}
if (-not $SdkRoot) {
    $SdkRoot = [Environment]::GetEnvironmentVariable("MSFS2024_SDK", "User")
}
if (-not $SdkRoot) {
    throw "MSFS2024_SDK is not configured. Install the current MSFS 2024 SDK and EFB samples."
}

$sdk = [System.IO.Path]::GetFullPath($SdkRoot)
$sampleSources = Join-Path $sdk "Samples\DevmodeProjects\EFB\PackageSources"
$efbApi = Join-Path $sampleSources "efb_api"
$msfsSdk = Join-Path $sampleSources "vendor\microsoft-msfs-sdk-2.1.1.tgz"
foreach ($required in @($efbApi, $msfsSdk)) {
    if (-not (Test-Path -LiteralPath $required)) {
        throw "The SDK EFB sample is incomplete; missing: $required"
    }
}

$staging = [System.IO.Path]::GetFullPath((Join-Path $root ".sdk"))
if (-not $staging.StartsWith($root + [System.IO.Path]::DirectorySeparatorChar, [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "Unsafe EFB SDK staging path: $staging"
}
if (Test-Path -LiteralPath $staging) {
    Remove-Item -LiteralPath $staging -Recurse -Force
}
New-Item -ItemType Directory -Force (Join-Path $staging "vendor") | Out-Null
Copy-Item -LiteralPath $efbApi -Destination (Join-Path $staging "efb_api") -Recurse
Copy-Item -LiteralPath $msfsSdk -Destination (Join-Path $staging "vendor\microsoft-msfs-sdk-2.1.1.tgz")
Write-Host "Prepared EFB SDK dependencies under $staging"
