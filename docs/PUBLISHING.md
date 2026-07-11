# Publishing to a Separate GitHub Repository

This directory is intended to become the root of a repository separate from the desktop MSFS State Keeper project.

Suggested repository name:

```text
msfs-state-keeper-addon
```

Suggested description:

```text
Native MSFS 2024 Community add-on that learns and restores allowlisted cockpit settings, with an in-simulator EFB app.
```

Suggested topics:

```text
msfs msfs2024 flight-simulator wasm efb simconnect
```

## Before the first push

From this directory:

```powershell
powershell -ExecutionPolicy Bypass -File .\verify.ps1
powershell -ExecutionPolicy Bypass -File .\release.ps1
```

Review that generated `out/`, `PackageSources/html_ui/`, compiled WASM, SDK staging, and npm dependencies remain ignored.

When publication is explicitly authorized, initialize this directory as its own repository, create the initial commit, and connect it to the new empty GitHub repository. Do not add it to the existing desktop/EXE repository.

## First release

1. Tag the source commit as `v0.2.1`.
2. Create a GitHub release using the matching `CHANGELOG.md` entry.
3. Upload these generated assets from `out/package/`:

   ```text
   msfs-state-keeper-addon-0.2.1.zip
   msfs-state-keeper-addon-0.2.1.zip.sha256
   ```

4. Confirm that the ZIP extracts to one top-level `msfs-state-keeper-addon` folder.
5. Keep the automatically generated GitHub source archives in addition to the installable ZIP.

Public CI intentionally runs only SDK-independent verification. Production WASM and EFB release builds require a locally installed MSFS 2024 SDK and must be created with `release.ps1`.
