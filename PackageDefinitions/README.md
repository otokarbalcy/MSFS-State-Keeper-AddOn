# Package definitions

`msfs-state-keeper-addon.xml` is the current SDK package definition for the standalone module and EFB app. Open the repository-root `StateKeeperAddonProject.xml` from MSFS 2024 Developer Mode to inspect or build it with the Project Editor.

The distributable Community package is also assembled under `out/package` by `package.ps1`. Use `-RequireEfb` for the full package; omitting it retains the supported headless fallback.
