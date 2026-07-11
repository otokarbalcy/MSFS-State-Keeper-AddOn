$ErrorActionPreference = "Stop"
$root = [System.IO.Path]::GetFullPath((Split-Path -Parent $MyInvocation.MyCommand.Path))

$requiredFiles = @(
    "VERSION",
    "README.md",
    "CHANGELOG.md",
    "CONTRIBUTING.md",
    "LICENSE",
    "THIRD_PARTY_NOTICES.md",
    ".gitignore",
    ".gitattributes",
    "build.ps1",
    "package.ps1",
    "release.ps1",
    "StateKeeperAddonProject.xml",
    "PackageDefinitions\msfs-state-keeper-addon.xml",
    "Sources\Efb\package.json",
    "Sources\Efb\package-lock.json",
    "licenses\AGPL-3.0.txt",
    "licenses\MSFS-EFB-SDK-MIT.txt"
)
foreach ($relative in $requiredFiles) {
    $path = Join-Path $root $relative
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        throw "Required repository file is missing: $relative"
    }
}

$version = (Get-Content -LiteralPath (Join-Path $root "VERSION") -Raw).Trim()
if ($version -notmatch '^\d+\.\d+\.\d+$') {
    throw "VERSION must use MAJOR.MINOR.PATCH format; found: $version"
}

[xml]$packageDefinition = Get-Content -LiteralPath (Join-Path $root "PackageDefinitions\msfs-state-keeper-addon.xml") -Raw
$packageVersion = [string]$packageDefinition.AssetPackage.Version
$efbPackage = Get-Content -LiteralPath (Join-Path $root "Sources\Efb\package.json") -Raw | ConvertFrom-Json
$efbLockText = Get-Content -LiteralPath (Join-Path $root "Sources\Efb\package-lock.json") -Raw
$efbLockVersionMatch = [regex]::Match($efbLockText, '"version"\s*:\s*"([^"]+)"')
if (-not $efbLockVersionMatch.Success) {
    throw "Could not read the root version from Sources/Efb/package-lock.json."
}
$efbLockVersion = $efbLockVersionMatch.Groups[1].Value
$versions = [ordered]@{
    VERSION = $version
    PackageDefinition = $packageVersion
    EfbPackage = [string]$efbPackage.version
    EfbLock = $efbLockVersion
}
$mismatch = $versions.GetEnumerator() | Where-Object { $_.Value -ne $version }
if ($mismatch) {
    $details = ($versions.GetEnumerator() | ForEach-Object { "$($_.Key)=$($_.Value)" }) -join ", "
    throw "Project versions are inconsistent: $details"
}

$licenseHash = (Get-FileHash -LiteralPath (Join-Path $root "LICENSE") -Algorithm SHA256).Hash
$canonicalLicenseHash = (Get-FileHash -LiteralPath (Join-Path $root "licenses\AGPL-3.0.txt") -Algorithm SHA256).Hash
if ($licenseHash -ne $canonicalLicenseHash) {
    throw "LICENSE and licenses/AGPL-3.0.txt must contain the same canonical text."
}

$forbiddenReferences = Select-String -Path (Join-Path $root "package.ps1") -Pattern 'repositoryRoot|\.\.\\LICENSE|\.\.\\THIRD_PARTY_NOTICES' -AllMatches
if ($forbiddenReferences) {
    throw "package.ps1 still depends on files outside the standalone repository root."
}

$node = Get-Command node -ErrorAction SilentlyContinue
if (-not $node) {
    throw "Node.js is required to run the CommBus client tests."
}
& $node.Source (Join-Path $root "Tests\efb_client_tests.mjs")
if ($LASTEXITCODE -ne 0) {
    throw "EFB CommBus client tests failed with exit code $LASTEXITCODE."
}

Write-Host "Repository verification passed for version $version."
