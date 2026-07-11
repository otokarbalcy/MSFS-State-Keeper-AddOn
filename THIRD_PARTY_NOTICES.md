# Third-Party Notices

MSFS State Keeper Add-on is licensed under `AGPL-3.0-or-later`. Third-party components retain their own licenses.

## EFB runtime and build dependencies

| Component | Version | License | Source |
| --- | --- | --- | --- |
| MSFS EFB API (`@efb/efb-api`) | 1.0.3 | MIT | Bundled into the EFB application from the local MSFS 2024 SDK sample |
| Microsoft MSFS SDK (`@microsoft/msfs-sdk`) | 2.1.1 | MIT | Build API and external simulator-provided runtime; <https://github.com/microsoft/msfs-avionics-mirror/> |

The matching MIT notices are included in `licenses/MSFS-EFB-SDK-MIT.txt` and in every generated Community package.

## Build-only dependencies

The frontend build uses npm packages declared in `Sources/Efb/package.json`. They are development dependencies and are not copied as `node_modules` into the Community package. The MSFS 2024 SDK, EFB sample, and proprietary simulator tooling are local prerequisites and are not redistributed by this repository.

## License files

- `LICENSE` and `licenses/AGPL-3.0.txt` — MSFS State Keeper Add-on.
- `licenses/MSFS-EFB-SDK-MIT.txt` — MSFS EFB API and Microsoft MSFS SDK notices.
