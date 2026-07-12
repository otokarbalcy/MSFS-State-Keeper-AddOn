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

At a cold simulator start, repository hydration is retried after the first ready aircraft snapshot. No command or profile write is accepted until the primary or backup repository has loaded, or repeated in-flight checks confirm that no repository exists. If files exist but neither decodes, writes remain locked so corrupt or temporarily unavailable data cannot be replaced by defaults.

Automatic restore starts after cockpit stabilization. The reset guard suppresses transient observations immediately after each transmission. A normal below-threshold restore enters recording after one guard; a bulk-latched restore enters recording only after full convergence. Below-threshold operator changes then update the profile without automatic re-restore.

During startup and normal recording, the core compares the cockpit with the saved profile. A simultaneous mismatch count strictly greater than the persisted `bulk_change_threshold` is classified as an aircraft bulk reset/default event; the default threshold is 3. The profile remains unchanged and bulk restore becomes latched. After each reset guard, the module sends only values that still differ and repeats until the mismatch count reaches zero. Disabling automatic restore cancels the latch immediately.

The EFB reads `bulk_change_threshold` and `bulk_restore_active` from CommBus state and changes the threshold through a versioned command. WASM clamps the setting to the 1-24 allowlist range, marks the repository dirty, and persists it through the normal debounced `/work` save path.
