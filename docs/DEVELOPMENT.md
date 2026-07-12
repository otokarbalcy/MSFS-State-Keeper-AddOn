# Development

## Prerequisites

- Windows 10 or 11,
- Microsoft Flight Simulator 2024 SDK 1.7.2 or a compatible newer version,
- installed SDK Samples, including the EFB Template sample,
- Visual Studio 2019 with Desktop development with C++,
- the SDK's **MSFS 2024 WASM Standalone Module** toolset,
- Node.js 18.12 or newer with npm,
- internet access for the first npm dependency restore.

The SDK installer normally defines machine-level `MSFS2024_SDK`. `build.ps1` also accepts a process-level override.

## Repository verification without the MSFS SDK

```powershell
powershell -ExecutionPolicy Bypass -File .\verify.ps1
powershell -ExecutionPolicy Bypass -File .\build.ps1 -CoreOnly
```

This validates repository metadata, runs the Node CommBus tests, builds the portable C++ core, and runs its tests.

## Full build

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1 -WithEfb
```

The command:

1. builds and tests the simulator-independent C++ core,
2. runs the Node CommBus client tests,
3. builds the WASM module with Visual Studio 2019 and the `MSFS2024` toolset,
4. copies EFB API inputs from the installed SDK sample into ignored `Sources/Efb/.sdk/`,
5. restores npm dependencies when required,
6. typechecks and bundles the EFB application,
7. stages generated package inputs under `PackageSources/`.

The SDK sample itself is never modified.

For an EFB-only rebuild:

```powershell
powershell -ExecutionPolicy Bypass -File .\Sources\Efb\build.ps1
```

After an SDK upgrade:

```powershell
powershell -ExecutionPolicy Bypass -File .\Sources\Efb\build.ps1 -RefreshSdk -RestoreDependencies
```

## Package and release candidate

Assemble the full Community package:

```powershell
powershell -ExecutionPolicy Bypass -File .\package.ps1 -RequireEfb
```

Build, package, validate, and hash a complete release candidate:

```powershell
powershell -ExecutionPolicy Bypass -File .\release.ps1
```

Generated folders and ZIP files are written below `out/` and are not tracked. No script installs files into MSFS directories.

See [PUBLISHING.md](PUBLISHING.md) for the separate-repository setup and GitHub release checklist.

## Versioning

Update these files together:

- `VERSION`,
- `PackageDefinitions/msfs-state-keeper-addon.xml`,
- `Sources/Efb/package.json`,
- `Sources/Efb/package-lock.json`,
- `CHANGELOG.md`.

`verify.ps1` rejects inconsistent versions.

## Live MSFS test checklist

- the package mounts without console errors,
- the EFB icon and page render,
- EFB reaches `Connected to State Keeper`,
- first flight learns a profile after stabilization,
- changes are saved after the debounce interval,
- the next matching flight restores the profile,
- a cold simulator start does not write until `/work` repository hydration completes,
- a mismatch count above the configured bulk threshold preserves the profile and retries remaining restores until complete convergence,
- changing the EFB bulk threshold updates CommBus state and survives a new simulator session,
- below-threshold operator changes after the startup reset guard are recorded without automatic re-restore,
- manual restore, automatic-restore switch, recording switch, and confirmed learning work,
- closing EFB does not stop headless restore or recording,
- Developer Mode console contains no new `MSFS State Keeper` errors.
