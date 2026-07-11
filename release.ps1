param(
    [ValidateSet("Debug", "Release")]
    [string]$Configuration = "Release"
)

$ErrorActionPreference = "Stop"
$root = [System.IO.Path]::GetFullPath((Split-Path -Parent $MyInvocation.MyCommand.Path))
$version = (Get-Content -LiteralPath (Join-Path $root "VERSION") -Raw).Trim()

Push-Location $root
try {
    & (Join-Path $root "verify.ps1")
    & (Join-Path $root "build.ps1") -WithEfb -Configuration $Configuration
    & (Join-Path $root "package.ps1") -RequireEfb

    $package = Join-Path $root "out\package\msfs-state-keeper-addon"
    $zip = Join-Path $root "out\package\msfs-state-keeper-addon-$version.zip"
    if (-not (Test-Path -LiteralPath $package -PathType Container)) {
        throw "Release package folder is missing: $package"
    }
    if (-not (Test-Path -LiteralPath $zip -PathType Leaf)) {
        throw "Release ZIP is missing: $zip"
    }

    $manifest = Get-Content -LiteralPath (Join-Path $package "manifest.json") -Raw | ConvertFrom-Json
    if ([string]$manifest.package_version -ne $version) {
        throw "Release manifest version does not match VERSION."
    }

    $layout = Get-Content -LiteralPath (Join-Path $package "layout.json") -Raw | ConvertFrom-Json
    foreach ($item in $layout.content) {
        $file = Join-Path $package ($item.path.Replace('/', '\'))
        if (-not (Test-Path -LiteralPath $file -PathType Leaf)) {
            throw "Layout entry is missing: $($item.path)"
        }
        if ((Get-Item -LiteralPath $file).Length -ne $item.size) {
            throw "Layout size mismatch: $($item.path)"
        }
    }

    $requiredPackageFiles = @(
        "modules\msfs-state-keeper.wasm",
        "html_ui\efb_ui\efb_apps\MSFSStateKeeper\StateKeeperApp.js",
        "html_ui\efb_ui\efb_apps\MSFSStateKeeper\StateKeeperApp.css",
        "html_ui\efb_ui\efb_apps\MSFSStateKeeper\Assets\app-icon.svg",
        "LICENSE",
        "THIRD_PARTY_NOTICES.md",
        "Licenses\AGPL-3.0.txt",
        "Licenses\MSFS-EFB-SDK-MIT.txt"
    )
    foreach ($relative in $requiredPackageFiles) {
        if (-not (Test-Path -LiteralPath (Join-Path $package $relative) -PathType Leaf)) {
            throw "Required release file is missing: $relative"
        }
    }

    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $archive = [System.IO.Compression.ZipFile]::OpenRead($zip)
    try {
        $entries = @($archive.Entries | ForEach-Object { $_.FullName.Replace('\', '/') })
        $requiredZipEntry = "msfs-state-keeper-addon/html_ui/efb_ui/efb_apps/MSFSStateKeeper/StateKeeperApp.js"
        if (-not ($entries -contains $requiredZipEntry)) {
            throw "Release ZIP does not contain the EFB runtime entry."
        }
    } finally {
        $archive.Dispose()
    }

    $hash = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash
    $hashFile = "$zip.sha256"
    $utf8NoBom = New-Object System.Text.UTF8Encoding -ArgumentList $false
    [System.IO.File]::WriteAllText($hashFile, "$hash *$(Split-Path -Leaf $zip)`n", $utf8NoBom)

    Write-Host "Release candidate ready: $zip"
    Write-Host "SHA-256: $hash"
    Write-Host "Checksum file: $hashFile"
} finally {
    Pop-Location
}
