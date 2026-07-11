param(
    [string]$EfbPackageRoot,
    [switch]$RequireEfb,
    [string]$OutputDirectory
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$versionFile = Join-Path $root "VERSION"
if (-not (Test-Path -LiteralPath $versionFile)) {
    throw "Missing VERSION file: $versionFile"
}
$version = (Get-Content -LiteralPath $versionFile -Raw).Trim()
if ($version -notmatch '^\d+\.\d+\.\d+$') {
    throw "VERSION must use MAJOR.MINOR.PATCH format; found: $version"
}
$outRoot = [System.IO.Path]::GetFullPath((Join-Path $root "out"))
if (-not $OutputDirectory) {
    $OutputDirectory = Join-Path $outRoot "package\msfs-state-keeper-addon"
}
$destination = [System.IO.Path]::GetFullPath($OutputDirectory)
if (-not $destination.StartsWith($outRoot, [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "OutputDirectory must remain under $outRoot"
}

$wasm = Join-Path $root "PackageSources\modules\msfs-state-keeper.wasm"
if (-not (Test-Path -LiteralPath $wasm)) {
    throw "Missing compiled WASM module. Run .\build.ps1 with a current MSFS2024_SDK first."
}

if (Test-Path -LiteralPath $destination) {
    Remove-Item -LiteralPath $destination -Recurse -Force
}
New-Item -ItemType Directory -Force (Join-Path $destination "modules"), (Join-Path $destination "Licenses") | Out-Null
Copy-Item -LiteralPath $wasm -Destination (Join-Path $destination "modules\msfs-state-keeper.wasm")

$localEfb = Join-Path $root "PackageSources\html_ui"
if (Test-Path -LiteralPath $localEfb -PathType Container) {
    Copy-Item -LiteralPath $localEfb -Destination $destination -Recurse -Force
} elseif ($RequireEfb) {
    throw "Missing staged EFB application. Run .\build.ps1 -WithEfb first."
} else {
    Write-Warning "No staged EFB application found; assembling the supported headless fallback package."
}

if ($EfbPackageRoot) {
    $efbRoot = [System.IO.Path]::GetFullPath($EfbPackageRoot)
    if (-not (Test-Path -LiteralPath $efbRoot -PathType Container)) {
        throw "EfbPackageRoot does not exist: $efbRoot"
    }
    Get-ChildItem -LiteralPath $efbRoot -Force | Where-Object { $_.Name -notin @("manifest.json", "layout.json") } | ForEach-Object {
        Copy-Item -LiteralPath $_.FullName -Destination $destination -Recurse -Force
    }
}

Copy-Item -LiteralPath (Join-Path $root "LICENSE") -Destination (Join-Path $destination "LICENSE")
Copy-Item -LiteralPath (Join-Path $root "THIRD_PARTY_NOTICES.md") -Destination (Join-Path $destination "THIRD_PARTY_NOTICES.md")
Copy-Item -LiteralPath (Join-Path $root "licenses\AGPL-3.0.txt") -Destination (Join-Path $destination "Licenses\AGPL-3.0.txt")
Copy-Item -LiteralPath (Join-Path $root "licenses\MSFS-EFB-SDK-MIT.txt") -Destination (Join-Path $destination "Licenses\MSFS-EFB-SDK-MIT.txt")

$manifest = [ordered]@{
    dependencies = @()
    content_type = "MISC"
    title = "MSFS State Keeper Add-on"
    manufacturer = "MSFS State Keeper"
    creator = "MSFS State Keeper contributors"
    package_version = $version
    minimum_game_version = "1.0.0"
    release_notes = [ordered]@{
        neutral = [ordered]@{
            LastUpdate = "2026-07-11T00:00:00Z"
            OlderHistory = "Fixed EFB page startup on the simulator's window-based JavaScript runtime."
        }
    }
}
$utf8NoBom = New-Object System.Text.UTF8Encoding -ArgumentList $false
[System.IO.File]::WriteAllText(
    (Join-Path $destination "manifest.json"),
    ($manifest | ConvertTo-Json -Depth 8),
    $utf8NoBom)

$layoutItems = @()
Get-ChildItem -LiteralPath $destination -Recurse -File | Where-Object { $_.Name -ne "layout.json" } | Sort-Object FullName | ForEach-Object {
    $relative = $_.FullName.Substring($destination.Length).TrimStart('\').Replace('\', '/')
    $layoutItems += [ordered]@{
        path = $relative
        size = $_.Length
        date = $_.LastWriteTimeUtc.ToFileTimeUtc()
    }
}
[System.IO.File]::WriteAllText(
    (Join-Path $destination "layout.json"),
    (@{ content = $layoutItems } | ConvertTo-Json -Depth 6),
    $utf8NoBom)

$zip = Join-Path (Split-Path -Parent $destination) "msfs-state-keeper-addon-$version.zip"
if (Test-Path -LiteralPath $zip) {
    Remove-Item -LiteralPath $zip -Force
}
Compress-Archive -Path $destination -DestinationPath $zip -CompressionLevel Optimal
Write-Host "Package folder: $destination"
Write-Host "Package ZIP:    $zip"
