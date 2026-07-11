# EFB application

This directory contains the complete TypeScript/TSX MSFS 2024 EFB application. It uses the current SDK EFB API and the Microsoft MSFS SDK without modifying or vendoring the installed SDK samples.

Build and stage it from this directory:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

On the first build, `prepare_sdk.ps1` copies the required EFB API and SDK archive from `MSFS2024_SDK` into ignored local `.sdk/`, and npm restores the declared packages. Use `-RefreshSdk -RestoreDependencies` after upgrading the simulator SDK.

The build output is staged under the repository-root `PackageSources/html_ui/efb_ui/efb_apps/MSFSStateKeeper` for the package builder. It communicates only through:

- command event: `MSFS.StateKeeper.Command.v1`
- state event: `MSFS.StateKeeper.State.v1`

The WASM module remains the source of truth and continues running while the EFB is closed. The app provides connection and phase status, active aircraft/profile information, manual restore, confirmed learning, automatic-restore and recording switches, and a saved-values view.
