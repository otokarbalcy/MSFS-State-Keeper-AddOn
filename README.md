# MSFS State Keeper Add-on

MSFS State Keeper is a native Microsoft Flight Simulator 2024 Community add-on that remembers a safe, allowlisted set of cockpit settings for each aircraft and restores them on the next flight.

It runs entirely inside MSFS as a standalone WASM module. The included EFB app shows the active aircraft and profile, reports the current State Keeper phase, and provides manual controls.

## Features

- automatic first-flight profile learning,
- profiles keyed by the exact aircraft `TITLE + ATC_ID`,
- automatic or manual restore after cockpit stabilization,
- recording of later allowlisted cockpit changes,
- cold-start storage hydration to prevent an unavailable saved repository from being replaced with defaults,
- configurable bulk-change threshold with restore retries until every saved value is confirmed in the cockpit,
- reset guard followed by normal recording of changes that stay within the bulk threshold,
- in-simulator EFB status, restore, learn, and recording controls,
- private persistent storage; no external application is required.

## Installation

1. Download the latest `msfs-state-keeper-addon-<version>.zip` release asset.
2. Close Microsoft Flight Simulator 2024.
3. Extract the `msfs-state-keeper-addon` folder into your MSFS 2024 `Community2024` directory.
4. Confirm that the final path contains:

   ```text
   Community2024\msfs-state-keeper-addon\manifest.json
   ```

5. Start MSFS 2024.

To update, replace the existing `msfs-state-keeper-addon` folder. Do not install two versions at the same time.

## Usage

On the first flight with an aircraft, State Keeper waits for the cockpit to become ready and stable, then learns the supported settings. Continue using the cockpit normally; later allowlisted changes are recorded automatically.

On the next flight with the same aircraft identity, the saved profile is restored automatically after stabilization. After the startup reset guard ends, changes that stay within the configured bulk threshold are recorded normally. A change above the threshold preserves the profile and retries restore until the cockpit matches it.

Open **EFB → Apps → MSFS State Keeper** to:

- check module connection, aircraft identity, phase, and profile status,
- restore the current profile immediately,
- enable or disable automatic restore,
- pause or resume cockpit-change recording,
- configure the persisted bulk threshold (default 3; bulk starts above the selected value),
- replace the active profile with current values using the two-step **Learn current** confirmation,
- inspect the saved values.

Profiles are stored in the add-on's private WASM `/work` directory as `state_keeper_profiles.json`. Do not edit that file while MSFS is running.

## Scope and safety

State Keeper restores only its explicit allowlist. It does not replay arbitrary SimVars, LVARs, BVARs, or events. Aircraft-specific systems outside that allowlist, Windows tray controls, global hotkeys, and external diagnostic tools are intentionally not part of this add-on.

## Building from source

See [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md). The MSFS 2024 SDK and its EFB samples are local prerequisites and are not included in this repository.

## License

MSFS State Keeper Add-on is licensed under [AGPL-3.0-or-later](LICENSE). See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for bundled third-party components.
