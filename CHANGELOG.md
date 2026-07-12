# Changelog

All notable changes to MSFS State Keeper Add-on are documented here.

## [0.3.0] - 2026-07-12

### Added

- persistent `bulk_change_threshold` setting, configurable from 1 to 24 in the EFB,
- latched bulk restore mode that retries remaining profile mismatches until the cockpit fully matches the saved profile,
- EFB and WASM diagnostic status for active bulk restore retry.

### Changed

- bulk classification now means a simultaneous mismatch count strictly greater than the configured threshold; the default threshold is 3.

## [0.2.2] - 2026-07-12

### Fixed

- deferred `/work` repository hydration until persistent storage is visible in the first flight, preventing cold-start defaults from replacing an existing profile,
- locked repository writes when both the primary and backup JSON are unreadable or invalid,
- ignored snapshots containing multiple simultaneous profile-mismatching changes, matching the desktop State Keeper bulk-reset safeguard,
- preserved normal recording after the startup reset guard so operator changes never trigger automatic re-restore.

## [0.2.1] - 2026-07-11

### Added

- standalone MSFS 2024 WASM State Keeper module,
- automatic learning, restore guard, allowlisted recording, and private `/work` persistence,
- native MSFS 2024 EFB application with status, restore, learn, and settings controls,
- versioned WASM/EFB CommBus protocol,
- host-native C++ and Node.js transport tests,
- reproducible local build, package, and release verification scripts.

### Fixed

- EFB startup in the simulator's ES2017/window-based Coherent runtime.

## Project status

Version 0.3.0 is prepared for live validation of persistent bulk-threshold configuration and restore-until-converged behavior. Version 0.2.1 established the validated WASM, profile persistence, automatic restore, EFB discovery, and EFB control baseline.
