# Purpose

- Owns the native MSFS 2024 EFB application and its frontend build pipeline.
- Provides a thin CommBus client for the standalone State Keeper WASM module.

# Ownership

- `src/StateKeeperApp.tsx` and `src/StateKeeperApp.scss` own the EFB app lifecycle, controls, status, controller-friendly view, and presentation.
- `src/StateKeeperClient.mjs` owns the versioned CommBus transport and remains directly testable under Node.js.
- `prepare_sdk.ps1`, `build.ps1`, `package.json`, and `build.js` own SDK dependency staging, typechecking, bundling, and package-source staging.
- `.sdk/`, `node_modules/`, `dist/`, and staged `PackageSources/html_ui/` content are generated and untracked.

# Local Contracts

- EFB never reads or writes profiles directly; it sends commands and renders state published by the WASM module.
- CommBus event names and protocol version must remain synchronized with `Sources/Wasm/StateKeeperModule.cpp`.
- Closing, suspending, or failing to load EFB must not affect headless automatic restore and recording.
- SDK samples are read-only inputs. Build preparation may copy required dependencies only into ignored local `.sdk/`.
- Controls must remain usable with mouse/touch and MSFS EFB gamepad navigation.
- The bulk threshold control publishes `set_bulk_change_threshold`, renders the module-confirmed value and retry state, and constrains input to the 1-24 allowlist range; persistence remains owned by WASM.

# Work Guidance

- Keep `StateKeeperClient.mjs` framework-independent and cover transport changes in `Tests/efb_client_tests.mjs`.
- Use SDK EFB components and app lifecycle classes instead of browser-only replacement frameworks.
- Show the module as connected only after receiving a valid protocol state message, not merely after CommBus service initialization.
- Target the simulator's ES2017/window-based Coherent runtime; do not dereference `globalThis` or newer browser APIs without a guarded fallback and a Node regression test.
- Preserve the `MSFSStateKeeper` internal app name and matching package/CSS path unless all consumers are migrated together.

# Verification

- Run `node Tests/efb_client_tests.mjs` from `addon/` after CommBus client changes.
- Run `powershell -ExecutionPolicy Bypass -File .\build.ps1` from this directory for typecheck, bundle, and staging.
- Run `powershell -ExecutionPolicy Bypass -File .\build.ps1 -RefreshSdk -RestoreDependencies` after SDK or dependency changes.
- Run `npm audit --omit=dev` to verify that packaged runtime dependencies have no reported vulnerabilities.
- EFB discovery, visual layout, controller navigation, and CommBus interaction require live MSFS 2024 verification.

# Child DOX Index
