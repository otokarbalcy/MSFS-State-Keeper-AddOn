# Contributing

Contributions are welcome through focused issues and pull requests.

## Before submitting a change

1. Read [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md).
2. Keep the standalone WASM module functional when EFB is closed or unavailable.
3. Preserve the restore allowlist; do not add arbitrary replay of aircraft variables or events.
4. Use only synthetic aircraft identities in tests and tracked fixtures.
5. Run:

   ```powershell
   powershell -ExecutionPolicy Bypass -File .\verify.ps1
   powershell -ExecutionPolicy Bypass -File .\build.ps1 -CoreOnly
   ```

6. For simulator-facing changes, run the full SDK build and document the live MSFS test performed.

Do not commit SDK files, npm dependencies, compiled WASM modules, generated packages, profiles, or simulator data.
