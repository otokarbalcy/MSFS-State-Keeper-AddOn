# Architecture

MSFS State Keeper Add-on has three layers:

1. `Sources/Core/` — simulator-independent C++ state machine, profile codec, restore allowlist, and conversion logic.
2. `Sources/Wasm/` — standalone MSFS 2024 module that owns SimConnect, profile persistence, restore decisions, and CommBus publication.
3. `Sources/Efb/` — TypeScript/TSX EFB client that displays state and sends commands through CommBus.

The WASM module is the source of truth. EFB never reads or writes profile files directly, and State Keeper continues to operate when EFB is closed.

## Runtime data flow

```text
MSFS SimConnect data
        ↓
Standalone WASM module ↔ /work/state_keeper_profiles.json
        ↕ CommBus v1
MSFS EFB application
```

Restore is limited to the catalog in `Sources/Core/StateKeeperTypes.cpp`. Profiles are keyed by exact `TITLE + ATC_ID`, while `ATC_MODEL` and `ATC_FLIGHT_NUMBER` form the cockpit-ready gate.

## Persistence

`/work` is the persistent, package-private writable filesystem exposed by MSFS WASM. Package content is read-only at runtime. The module writes a primary JSON repository plus a backup and uses a temporary file during replacement.
