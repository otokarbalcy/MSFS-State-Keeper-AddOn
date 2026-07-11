# Changelog

All notable changes to MSFS State Keeper Add-on are documented here.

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

Version 0.2.1 is the first GitHub-ready standalone add-on release candidate. Live WASM, profile persistence, automatic restore, EFB discovery, and EFB controls have been validated in MSFS 2024.
