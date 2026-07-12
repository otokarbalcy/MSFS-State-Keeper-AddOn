# Purpose

- Owns the self-contained MSFS 2024 Community add-on implementation of MSFS State Keeper.
- Serves as the complete root of a standalone source repository and release workflow.

# Ownership

- `Sources/Core/` owns simulator-independent state, profile, conversion, and persistence logic.
- `Sources/Wasm/` owns the MSFS 2024 standalone WASM adapter, SimConnect integration, `/work` access, and CommBus endpoint.
- `Sources/Efb/` owns the complete SDK-based EFB application, tested CommBus client, local SDK dependency preparation, and frontend build pipeline.
- `PackageSources/` and `PackageDefinitions/` own package inputs; generated packages and binaries are not tracked.
- `Tests/` owns host-native regression tests for the core.
- `docs/`, repository-root Markdown files, `verify.ps1`, `release.ps1`, and `.github/` own public documentation, repository validation, release preparation, and public CI metadata.

# Local Contracts

- Runtime writes are restricted to this add-on's WASM `/work` directory.
- Restore remains allowlist-based; arbitrary SimVars, LVARs, BVARs, and events must not be replayed.
- The EFB is a client only. The standalone WASM module owns session state, profiles, and restore decisions and must run correctly while the EFB is closed.
- Profiles use synthetic identities in tracked fixtures and tests.
- Installing or removing the built package from `Community2024` is a manual operator action; build scripts must not modify simulator folders.
- The add-on remains licensed under `AGPL-3.0-or-later` and distributed source must retain applicable notices.
- The repository must remain self-contained: build, package, license, verification, and release files may not depend on a parent desktop/EXE repository.
- Public `README.md` remains concise, English-language, and focused on installation and use; development detail belongs in `docs/DEVELOPMENT.md`.

# Work Guidance

- Keep the core buildable without the MSFS SDK so state-machine and conversion behavior can be tested offline.
- Use the MSFS 2024 standalone-module template/toolset. Do not silently build against an MSFS 2020 SDK.
- Build WASM with Visual Studio 2019 and the `MSFS2024` platform toolset installed by the current SDK.
- Keep simulator callbacks non-blocking and single-threaded. Batch small profile writes and avoid broad per-frame polling.
- CommBus messages use versioned JSON objects and stable event names beginning with `MSFS.StateKeeper.`.
- EFB SDK dependencies must be staged from the installed SDK into ignored local `.sdk/`; do not modify or track copies of the SDK samples.
- First-session learning may create a profile only after cockpit identity is ready and the stabilization delay has elapsed; restore never runs without an exact profile key.
- Cold-start persistence remains write-locked until `/work` repository hydration succeeds or repeated in-flight checks confirm that no profile repository exists; invalid primary and backup files must never be replaced with defaults.
- Automatic restore starts once after stabilization; repeat transmissions are allowed only while a detected bulk mismatch keeps the restore latch active.
- `bulk_change_threshold` is persisted in the repository, defaults to 3, and is configurable from 1 to the allowlist size through EFB; bulk means a simultaneous profile-mismatch count strictly greater than the threshold.
- A detected bulk reset/default event preserves the complete profile and starts a latched restore cycle. Retry only remaining mismatches after each reset guard until the cockpit fully matches, or stop immediately when automatic restore is disabled.
- Below-threshold operator changes after normal restore must update the profile and must not trigger automatic re-restore.

# Verification

- Run `powershell -ExecutionPolicy Bypass -File .\build.ps1 -CoreOnly` for host-native core tests.
- Run `powershell -ExecutionPolicy Bypass -File .\verify.ps1` for repository metadata, license, version, and CommBus transport checks.
- Run `powershell -ExecutionPolicy Bypass -File .\build.ps1` with a current `MSFS2024_SDK` to build the standalone WASM module.
- Run `powershell -ExecutionPolicy Bypass -File .\build.ps1 -WithEfb` for the production WASM plus EFB build.
- Run `powershell -ExecutionPolicy Bypass -File .\package.ps1 -RequireEfb` to assemble the full Community package under `out/package`; omit `-RequireEfb` only for the supported headless fallback.
- Verify EFB discovery, controller navigation, CommBus commands, and status updates in MSFS 2024.
- Run `powershell -ExecutionPolicy Bypass -File .\release.ps1` before publishing a release asset; it must produce a validated ZIP and SHA-256 file without installing into Community.
- Live restore, persistence, lifecycle, and EFB behavior require MSFS 2024 and cannot be fully verified offline.

# Child DOX Index

- `Sources/Efb/` - native SDK EFB application, CommBus client, and frontend build pipeline; see `Sources/Efb/AGENTS.md`.
